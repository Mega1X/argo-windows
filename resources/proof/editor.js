(() => {
  if (window.top !== window || chrome.extension.inIncognitoContext) return;
  if (globalThis.argoProofInstalled) { globalThis.argoProofInstalled.enable(); return; }

  const limit = 8192;
  const fields = "textarea, input, [contenteditable]";
  const restricted = /pass(?:word|code|phrase)|one-time|otp|pin(?:code)?\b|card.?number|credit.?card|cc-(?:num|exp|csc)|cv[cv]|security.?code|verification.?code|authenticat(?:ion|or).?code|recovery.?phrase|seed.?phrase|social.?security/i;
  const block = "p, li, blockquote, pre, div, h1, h2, h3, h4, h5, h6";
  let enabled = true, field = null, timer, revision = 0, composing = false;
  let host, shadow, badge, panel, issues = [], snapshot, pendingOpen = false;
  let rewrite = null, continuation = null, replacing = false;
  let selected = 0, ignore = new Set(), resizeObserver, paintedHighlight;

  function active() {
    let el = document.activeElement;
    while (el?.shadowRoot?.activeElement) el = el.shadowRoot.activeElement;
    return el;
  }
  function protectedLabel(el, matches) {
    const labels = el.labels || [];
    const ids = (el.getAttribute('aria-labelledby') || '').trim().split(/\s+/).filter(Boolean);
    if (labels.length + ids.length > 8) return true;
    const scope = el.getRootNode();
    const sources = [...labels, ...ids.map(id => scope.getElementById?.(id))];
    for (const label of sources) {
      if (!label || el.contains(label)) return true;
      let text = '', count = 0;
      function read(node) {
        if (++count > 64 || text.length > 512) return false;
        if (node.nodeType === 3) {
          if (node.length > 512 - text.length) return false;
          text += node.data + ' ';
        } else if (!node.matches?.('input,textarea,select,[contenteditable]')) {
          for (const child of node.childNodes) if (!read(child)) return false;
        }
        return true;
      }
      if (!read(label) || matches(text)) return true;
    }
    return false;
  }
  function editor(el) {
    if (!(el instanceof Element) || el === host || !el.isConnected) return null;
    let e = el.closest(fields);
    if (!e || e.readOnly || e.disabled || e.closest('[inert], [hidden], [aria-hidden="true"], [aria-readonly="true"], [aria-disabled="true"], [role="code"], pre, code, .monaco-editor, .cm-editor')) return null;
    if (e instanceof HTMLInputElement && !["text",""].includes(e.type)) return null;
    if (!(e instanceof HTMLInputElement || e instanceof HTMLTextAreaElement) && !e.isContentEditable) return null;
    if (e.isContentEditable) while (e.parentElement?.isContentEditable) e = e.parentElement;
    const hints = ["autocomplete","name","id","aria-label","placeholder"];
    if (hints.some(key => restricted.test(e.getAttribute(key) || "")) ||
        protectedLabel(e, text => restricted.test(text)) ||
        !["", "none"].includes(getComputedStyle(e).getPropertyValue("-webkit-text-security"))) return null;
    return e;
  }
  function capture(e) {
    if (!e || editor(e) !== e) return null;
    if (!e.isContentEditable) {
      const value = e.value, caret = e.selectionStart ?? value.length;
      // Preserve the entire word boundary, even in a very long input.
      const start = caret === 0 ? 0 : value.lastIndexOf("\n", caret - 1) + 1;
      const next = value.indexOf("\n", caret);
      const end = next < 0 ? value.length : next;
      if (end - start > limit) return null;
      return {e, node:e, base:start, text:value.slice(start,end)};
    }
    const sel = e.getRootNode().getSelection?.() || window.getSelection();
    if (!sel?.anchorNode || !e.contains(sel.anchorNode)) return null;
    const anchor = sel.anchorNode.nodeType === Node.ELEMENT_NODE ? sel.anchorNode : sel.anchorNode.parentElement;
    let part = anchor?.closest(block);
    if (!part || !e.contains(part)) part = e;
    // Editors with nested blocks: checking just the current text run avoids fictitious ranges.
    if (part.querySelector(block + ", br, [contenteditable=false]")) {
      if (sel.anchorNode.nodeType !== Node.TEXT_NODE) return null;
      part = sel.anchorNode;
    }
    const text = part.textContent || "";
    if (text.length > limit || !text) return null;
    return {e,node:part,base:0,text};
  }
  function richRange(s, i) {
    if (!s.e.isContentEditable) return null;
    if (!s.node.isConnected || s.node.textContent !== s.text) return null;
    const nodes = [];
    if (s.node.nodeType === Node.TEXT_NODE) nodes.push(s.node);
    else {
      const walker = document.createTreeWalker(s.node,NodeFilter.SHOW_TEXT);
      for (let n=walker.nextNode(); n; n=walker.nextNode()) nodes.push(n);
    }
    let start = 0;
    for (const n of nodes) {
      const end = start + n.length;
      if (i.start >= start && i.end <= end) {
        const r = document.createRange(); r.setStart(n,i.start-start); r.setEnd(n,i.end-start);
        return r;
      }
      start=end;
    }
    return null;
  }
  function stillCurrent(s) {
    if (!s || field !== s.e || !s.e.isConnected || editor(s.e) !== s.e) return false;
    if (s.e.isContentEditable) return s.node.isConnected && s.e.contains(s.node) && s.node.textContent === s.text;
    const v=s.e.value;
    return (!s.base || v[s.base-1] === "\n") && v.slice(s.base,s.base+s.text.length) === s.text
      && (s.base+s.text.length === v.length || v[s.base+s.text.length] === "\n");
  }
  function element(name, value, className) {
    const n=document.createElement(name);
    if (value !== undefined) n.textContent=value;
    if (className) n.className=className;
    return n;
  }
  function hide() {
    if (paintedHighlight) { CSS.highlights?.delete("argo-proof-spelling"); paintedHighlight=false; }
    if (host) host.hidden = true;
    if (panel) {
      panel.replaceChildren();
      panel.hidden=true;
      panel.inert=false;
      panel.removeAttribute("aria-busy");
    }
    issues=[]; snapshot=null; selected=0; rewrite=null; continuation=null;
    badge?.setAttribute("aria-expanded","false");
  }
  function begin(e) {
    const target=enabled ? editor(e) : null;
    if (target !== field) {
      revision++; clearTimeout(timer); hide(); pendingOpen=false; ignore.clear(); composing=false;
      resizeObserver?.disconnect(); field=target;
      if (target) { resizeObserver ||= new ResizeObserver(position); resizeObserver.observe(target); }
    }
    if (target && enabled) schedule();
  }
  function schedule(immediate=false) {
    clearTimeout(timer);
    const ticket=++revision;
    if (!enabled || composing || rewrite || !field) return;
    timer=setTimeout(() => check(ticket),immediate?0:410);
  }
  function sameParagraph(a, b) {
    return !!a && !!b && a.e === b.e && a.node === b.node && a.base === b.base && a.text === b.text;
  }
  async function check(ticket) {
    if (ticket !== revision || document.hidden || composing || rewrite) return;
    if (!field || editor(active()) !== field) { if (continuation) hide(); return; }
    const s=capture(field);
    const review = continuation;
    if (review && !sameParagraph(s,review.paragraph)) { hide(); schedule(); return; }
    if (!s || !s.text.trim()) {hide();return;}
    const language=field.closest("[lang]")?.lang || document.documentElement.lang || navigator.language;
    if (language && !/^en(?:-|$)/i.test(language)) {hide();return;}
    let reply;
    try { reply=await chrome.runtime.sendMessage({type:"lint",text:s.text,language}); }
    catch { if (ticket === revision) hide(); return; }
    if (ticket !== revision) return;
    if (!stillCurrent(s) || composing || document.hidden || reply?.stale) {
      if (review && continuation === review) hide();
      return;
    }
    if (review && (continuation !== review || editor(active()) !== field || !sameParagraph(capture(field),s))) {
      hide(); return;
    }
    continuation=null;
    if (!reply || reply.error) {hide(); if (pendingOpen) {showStatus(reply?.error || "Proof is unavailable.");pendingOpen=false;} return;}
    snapshot=s;
    issues=(reply.issues || []).filter(i => Number.isInteger(i.start) && Number.isInteger(i.end) && i.start>=0 && i.end>i.start && i.end<=s.text.length
      && s.text.slice(i.start,i.end)===i.text && !ignore.has(i.start+"|"+i.text+"|"+i.detail) && i.suggestions?.length
      && (!field.isContentEditable || richRange(s,i)));
    selected = review ? Math.max(0, issues.findIndex(i => i.start >= review.from))
                      : Math.min(selected, Math.max(issues.length - 1, 0));
    if (!issues.length) {
      hide();
      if (review || pendingOpen) showStatus("No suggestions in this paragraph.");
      pendingOpen=false;return;
    }
    installUI(); host.hidden=false;
    badge.textContent=issues.length===1?"Proof · 1":("Proof · "+issues.length);
    badge.setAttribute("aria-label","Review "+issues.length+" writing suggestions");
    if (CSS.highlights && typeof Highlight!=="undefined" && field.isContentEditable) {
      const ranges=issues.map(i=>richRange(s,i)).filter(Boolean);
      CSS.highlights.set("argo-proof-spelling",new Highlight(...ranges)); paintedHighlight=true;
    }
    if (review || pendingOpen || !panel.hidden) render(review?.keyboard ? ".change" : null);
    pendingOpen=false; position();
  }
  function showStatus(msg) {
    installUI(); host.hidden=false; badge.textContent=msg; badge.setAttribute("aria-label",msg); position();
  }
  function installUI() {
    if(host) return;
    host=element("div"); host.setAttribute("data-argo-proof","");
    host.style.cssText="position:fixed!important;width:max-content!important;z-index:2147483646!important;max-width:min(310px,95vw)!important;margin:0!important;padding:0!important;border:0!important;";
    host.hidden=true;
    shadow=host.attachShadow({mode:"closed"});
    const style=element("style");
    style.textContent=`
      :host{color-scheme:light dark} :host([hidden]){display:none!important}
      *{box-sizing:border-box} [hidden]{display:none!important}
      button{font:inherit;color:inherit;cursor:pointer}
      .badge,.panel{background:light-dark(rgba(251,250,247,.97),rgba(37,39,42,.97));color:light-dark(#242622,#f0f2eb);border:1px solid light-dark(#b1b7a9,#686d65);box-shadow:0 3px 14px #0002;color-scheme:light dark}
      .badge{font:600 12px system-ui;padding:5px 10px;border-radius:16px;float:right}
      .panel{clear:both;width:min(292px,92vw);border-radius:16px;padding:12px 14px;font:13px/1.45 system-ui}
      .panel .head{letter-spacing:.01em}
      .head,.row,.foot{display:flex;align-items:center;gap:7px}.head,.foot{justify-content:space-between}
      .head,.foot{font-size:11px}.head{font-weight:600}.detail{margin:8px 0 10px}
      .steps{display:inline-flex;align-items:center;gap:2px;font-variant-numeric:tabular-nums}
      .steps:has(button){padding:1px;border-radius:16px;background:light-dark(#eff0eb,#343735)}
      .steps span{min-width:4ch;text-align:center}
      .step{display:grid;place-items:center;width:30px;height:30px;padding:0;border:0;border-radius:50%;background:transparent;font-size:16px}
      .step:hover{background:light-dark(#dadfd6,#494e48)}
      .step:active{background:light-dark(#cdd3c8,#565d54)}
      .panel[aria-busy=true] .row{opacity:.65}
      .row{flex-wrap:wrap}.old{text-decoration:line-through;text-decoration-color:#b96c67;overflow-wrap:anywhere}
      .change{padding:4px 9px;border-radius:7px;background:light-dark(#e0eddf,#344b39);border:1px solid light-dark(#b4c7ae,#59775d);overflow-wrap:anywhere}
      .choice{font:inherit;border:1px solid light-dark(#b1b7a9,#686d65);border-radius:7px;padding:4px 8px;background:transparent}.choice[aria-pressed=true]{background:light-dark(#e0eddf,#344b39)}
      .review{max-height:min(34vh,240px);overflow:auto}.review small{display:block;margin-top:8px}.before,.after{white-space:pre-wrap;overflow-wrap:anywhere;margin:2px 0 8px}.after{font-weight:600}
      .plain{min-height:32px;border:0;padding:5px 8px;background:none;border-radius:6px;font:500 12px system-ui}
      button:focus-visible{outline:2px solid Highlight;outline-offset:2px}.foot{margin-top:10px}
      @supports(backdrop-filter:blur(8px)){@media(prefers-reduced-transparency:no-preference) and (prefers-contrast:no-preference){
        .panel{background:light-dark(rgba(251,250,247,.93),rgba(37,39,42,.93));backdrop-filter:blur(12px) saturate(1.08)}
      }}
      @media(prefers-reduced-motion:no-preference){.panel{animation:enter .11s ease-out}@keyframes enter{from{opacity:.3;transform:translateY(-2px)}}}
      @media(forced-colors:active){button,.panel{border:1px solid ButtonText}}
    `;
    shadow.append(style); badge=element("button","Proof","badge"); badge.type="button";badge.setAttribute("aria-expanded","false");shadow.append(badge);
    panel=element("section",undefined,"panel");panel.setAttribute("aria-label","Writing suggestions");panel.hidden=true;shadow.append(panel);
    badge.addEventListener("click",e=>{if(!e.isTrusted)return;if(rewrite || continuation){hide();return;}if(issues.length && panel.hidden) render();else {panel.hidden=true;badge.setAttribute("aria-expanded","false");if(!issues.length) hide();}position();});
    shadow.addEventListener("mousedown",e=>{if(e.button===0)e.preventDefault();});
    panel.addEventListener("keydown",e=>{
      if (!e.isTrusted || rewrite || issues.length < 2 || e.isComposing ||
          e.metaKey || e.ctrlKey || e.altKey || e.shiftKey) return;
      if (e.key === "ArrowLeft" || e.key === "ArrowRight") {
        e.preventDefault(); e.stopPropagation();
        turnSuggestion(e.key === "ArrowLeft" ? -1 : 1, ".change");
      }
    });
    document.documentElement.append(host);
  }
  function button(label, cls, fn) {
    const n=element("button",label,cls);n.type="button";n.onclick=e=>{if(e.isTrusted)fn();};return n;
  }
  function startRewrite(style = null, reserved = null) {
    const tool = globalThis.argoProofRewrite;
    // Invalidate any Harper response already in flight before presenting this selection.
    clearTimeout(timer); revision++; pendingOpen=false; hide();
    if (!enabled || !tool || !field || composing || document.hidden || editor(active()) !== field)
      return "Select editable text in a draft first.";
    const language = field.closest("[lang]")?.lang || document.documentElement.lang || navigator.language;
    if (language && !/^en(?:-|$)/i.test(language)) return "Local rewrites currently support English.";
    const s = reserved || tool.capture(field);
    if (!s) return "Select editable text within one paragraph (up to 2,048 characters).";
    rewrite = s;
    installUI(); host.hidden=false; panel.hidden=false;
    badge.textContent="Argo Proof"; badge.setAttribute("aria-label","Close rewrite");
    badge.setAttribute("aria-expanded","true");
    function show(style) {
      if (rewrite !== s) return;
      const heading=element("strong","Fix just this");
      const intro=element("p","Choose one local edit for your selection.","detail");
      const choices=element("div",undefined,"row");
      for (const option of tool.styles) {
        const n=button(option.label,"choice",()=>show(option));
        n.setAttribute("aria-pressed",String(style === option)); choices.append(n);
      }
      const review=element("div",undefined,"review");
      const foot=element("div",undefined,"foot");
      const cancel=button("Cancel rewrite","plain",()=>{hide();s.e.focus({preventScroll:true});});
      foot.append(cancel);
      if (style) {
        const edit=tool.suggestion(s.text,style);
        const notice=element("p",undefined,"detail"); notice.setAttribute("role","status");
        if (!edit) {
          notice.textContent="No matching phrase for this edit. Try another style.";
        } else if (s.runs && !tool.richTarget(s,edit)) {
          notice.textContent="This change crosses formatting. Select a phrase within one style to keep your formatting.";
        } else {
          notice.textContent="Review this change before applying it.";
          review.append(element("small","Before"),element("p",s.text,"before"),
            element("small","After"),element("p",edit.after,"after"));
          const accept=button("Apply rewrite","change",()=>{
            const valid=()=>rewrite===s && enabled && !composing && !document.hidden && editor(s.e)===s.e
              && (active()===host || editor(active())===s.e);
            const ok=tool.apply(s,edit,valid);
            hide();
            if (ok) schedule(true);
            else if (field === s.e) showStatus("Selection changed. Select the text again.");
          });
          foot.append(accept);
        }
        review.append(notice);
      }
      const moveFocus = !!shadow.activeElement;
      panel.replaceChildren(heading,intro,choices,review,foot);
      if (style && moveFocus) choices.querySelector('[aria-pressed="true"]')?.focus();
      position();
    }
    show(style);
    return "Review the selected text on the page.";
  }
  function replaceText(value) {
    replacing=true;
    try { return value ? document.execCommand("insertText",false,value) : document.execCommand("delete"); }
    finally { replacing=false; }
  }
  function turnSuggestion(delta, focus) {
    selected = (selected + delta + issues.length) % issues.length;
    render(focus);
  }
  function render(focus = null) {
    if(!issues.length || !snapshot)return;
    const i=issues[selected];
    panel.inert=false;
    panel.removeAttribute("aria-busy");
    panel.hidden=false;badge.setAttribute("aria-expanded","true");
    const head=element("div",undefined,"head");
    const steps=element("div",undefined,"steps");
    const count=element("span",(selected+1)+" of "+issues.length);
    count.setAttribute("role","status");
    steps.append(count);
    if (issues.length > 1) {
      for (const [delta,label,icon] of [[-1,"Previous suggestion","‹"],[1,"Next suggestion","›"]]) {
        const n=button(icon,"step",()=>turnSuggestion(delta,shadow.activeElement===n ? '[aria-label="'+label+'"]' : null));
        n.setAttribute("aria-label",label); n.title=label;
        if (delta < 0) steps.prepend(n); else steps.append(n);
      }
    }
    head.append(element("span","Argo Proof"),steps);
    const row=element("div",undefined,"row");
    row.append(element("span",i.text,"old"));
    for (const value of i.suggestions.slice(0,3)) {
      const n=button(value || "Remove","change",()=>apply(i,value));
      n.setAttribute("aria-label",value ? "Replace with "+value : "Remove repeated text");row.append(n);
    }
    const foot=element("div",undefined,"foot");
    foot.append(button("Ignore once","plain",()=>{
      ignore.add(i.start+"|"+i.text+"|"+i.detail); issues.splice(selected,1);
      selected=Math.min(selected,Math.max(0,issues.length-1)); if(issues.length)render();else hide();
      field?.focus({preventScroll:true});schedule(true);
    }));
    if(i.kind==="spelling" && /^[\p{L}][\p{L}\p{M}'’-]{1,47}$/u.test(i.text)){
      foot.append(button("Learn word","plain",async()=>{
        if(!stillCurrent(snapshot))return;
        const response=await chrome.runtime.sendMessage({type:"learn",word:i.text}).catch(()=>null);
        if(response?.saved){field?.focus({preventScroll:true});schedule(true);}
      }));
    }
    // Harper uses backticks for inline examples in its plain-text messages.
    const detail=(i.detail || "").replace(/`([^`\n]+)`/g,"“$1”");
    panel.replaceChildren(head,element("p",detail,"detail"),row,foot);position();
    if (focus) panel.querySelector(focus)?.focus({preventScroll:true});
  }
  function apply(i,value) {
    const s=snapshot;
    const keyboard = !!panel?.contains(shadow?.activeElement);
    if (!stillCurrent(s) || document.hidden || composing || (active()!==host && editor(active())!==s.e)) {hide();return;}
    const e=s.e;
    if (editor(active()) === e && !sameParagraph(capture(e),s)) { hide(); return; }
    e.focus({preventScroll:true});
    if(editor(active())!==e || !stillCurrent(s)) {hide();return;}
    const begin=s.base+i.start, end=s.base+i.end;
    if (!e.isContentEditable) {
      const a=e.selectionStart,b=e.selectionEnd,dir=e.selectionDirection;
      e.setSelectionRange(begin,end);
      const ok=replaceText(value);
      if (!ok || !e.isConnected) {hide();return;}
      const shift=p=>p<=begin?p:p>=end?p+value.length-(end-begin):begin+value.length;
      if(a!==null && b!==null)e.setSelectionRange(shift(a),shift(b),dir||"none");
    } else {
      const target=richRange(s,i), sel=e.getRootNode().getSelection?.() || window.getSelection();
      if(!target || !sel || target.toString()!==i.text){hide();return;}
      const saved=sel.rangeCount?sel.getRangeAt(0).cloneRange():null;
      const keep=saved && !saved.intersectsNode(target.startContainer);
      const sourceNode=target.startContainer, editA=target.startOffset, editB=target.endOffset;
      const caretA=sel.anchorNode===sourceNode?sel.anchorOffset:null, caretB=sel.focusNode===sourceNode?sel.focusOffset:null;
      sel.removeAllRanges();sel.addRange(target);
      const ok=replaceText(value);
      if (!ok) { hide(); return; }
      if(keep && saved.startContainer.isConnected){sel.removeAllRanges();sel.addRange(saved);}
      else if(sourceNode.isConnected && caretA!==null && caretB!==null){
        const shift=p=>Math.min(sourceNode.length,p<=editA?p:p>=editB?p+value.length-(editB-editA):editA+value.length);
        sel.setBaseAndExtent(sourceNode,shift(caretA),sourceNode,shift(caretB));
      }
    }
    // The native edit fires an input event during execCommand. Resume only after the
    // editor and selection have settled on the exact paragraph produced by this edit.
    const edited=capture(e);
    const expected={...s,text:s.text.slice(0,i.start)+value+s.text.slice(i.end)};
    if (!composing && !document.hidden && editor(active()) === e && sameParagraph(edited,expected) && !panel.hidden) {
      continuation={paragraph:edited,from:i.start,keyboard};
      panel.inert=true;
      panel.setAttribute("aria-busy","true");
      badge.setAttribute("aria-label","Close review");
    } else { hide(); }
    schedule(true);
  }
  function position() {
    if(!host || host.hidden || !field)return;
    const r=field.getBoundingClientRect();
    if(r.bottom<0 || r.top>innerHeight || r.right<0 || r.left>innerWidth){host.style.visibility="hidden";return;}
    host.style.visibility="visible";
    const width=host.offsetWidth || 90,height=host.offsetHeight||28;
    host.style.left=Math.max(4,Math.min(innerWidth-width-5,r.right-width))+"px";
    const below=r.bottom+3;host.style.top=Math.max(4,below+height<innerHeight?below:Math.min(innerHeight-height-4,r.top-height-3))+"px";
  }
  function enable(){enabled=true;begin(active());}
  globalThis.argoProofInstalled={enable};
  document.addEventListener("focusin",e=>{if(e.target!==host)begin(e.composedPath()[0]);},true);
  document.addEventListener("focusout",()=>queueMicrotask(()=>{if(active()!==host && !editor(active())){begin(null);}}),true);
  document.addEventListener("input",e=>{if(enabled && !replacing && field && editor(e.composedPath()[0])===field){hide();schedule();}},true);
  document.addEventListener("compositionstart",()=>{composing=true;revision++;hide();},true);
  document.addEventListener("compositionend",()=>{composing=false;schedule();},true);
  document.addEventListener("selectionchange",()=>{if(field?.isContentEditable && panel?.hidden !== false && editor(active())===field)schedule();});
  document.addEventListener("visibilitychange",()=>{if(document.hidden){revision++;hide();}else if(enabled)begin(active());});
  document.addEventListener("keydown",e=>{
    if (e.isTrusted && continuation && e.key === "Escape") {
      e.preventDefault(); clearTimeout(timer); revision++; hide(); return;
    }
    if (e.isTrusted && !rewrite && panel && !panel.hidden && issues.length && e.key==="Tab" &&
        !e.shiftKey && !e.ctrlKey && !e.altKey && !e.metaKey && editor(active()) === field) {
      e.preventDefault(); panel.querySelector(".change")?.focus({preventScroll:true}); return;
    }
    if (e.isTrusted && rewrite && e.key==="Tab" && active()!==host) {
      e.preventDefault(); panel.querySelector("button")?.focus(); return;
    }
    if (e.isTrusted && rewrite && e.key==="Escape") {
      e.preventDefault(); hide(); field?.focus({preventScroll:true}); return;
    }
    if(e.isTrusted && e.key==="Escape" && panel && !panel.hidden){panel.hidden=true;badge.setAttribute("aria-expanded","false");if(active()===host)field?.focus({preventScroll:true});}},true);
  let raf=0;const align=()=>{if(!raf && host && !host.hidden)raf=requestAnimationFrame(()=>{raf=0;position();});};
  window.addEventListener("scroll",align,{capture:true,passive:true});window.addEventListener("resize",align,{passive:true});
  chrome.runtime.onConnect.addListener(port=>{
    if (port.name !== "argo-proof-instruction" || port.sender?.id !== chrome.runtime.id ||
        port.sender.url !== chrome.runtime.getURL("popup.html")) return;
    const target=field;
    const tool=globalThis.argoProofRewrite;
    const language=target?.closest("[lang]")?.lang || document.documentElement.lang || navigator.language;
    const s=enabled && !composing && !document.hidden && target && editor(active())===target &&
      (!language || /^en(?:-|$)/i.test(language)) && tool?.capture(target);
    if (!s) { port.postMessage({error:"Select editable English text within one paragraph first."}); port.disconnect(); return; }
    // A port belongs to this content document and this actual popup. Nothing
    // about the selected text leaves it. Closing either endpoint abandons the grant.
    const token=crypto.randomUUID();
    const events=new AbortController();
    const timer=setTimeout(expire,90000);
    let spent=false;
    function clear() {
      spent=true; clearTimeout(timer); events.abort();
    }
    function expire() { clear(); port.disconnect(); }
    port.onDisconnect.addListener(clear);
    document.addEventListener("visibilitychange",()=>{if(document.hidden)expire();},{signal:events.signal});
    window.addEventListener("pagehide",expire,{signal:events.signal});
    document.addEventListener("input",event=>{if(editor(event.composedPath()[0])===target)expire();},{capture:true,signal:events.signal});
    document.addEventListener("focusin",event=>{if(editor(event.composedPath()[0])!==target)expire();},{capture:true,signal:events.signal});
    port.onMessage.addListener(message=>{
      if (spent) return;
      clear();
      const style=tool.styles.find(option=>option.id===message?.style);
      let result="The selection changed. Select the text again.";
      if (message?.token===token && style && enabled && !document.hidden && !composing && field===s.e &&
          editor(active())===s.e && tool.current(s,false)) result=startRewrite(style,s);
      port.postMessage({opened:rewrite===s,message:result});
      port.disconnect();
    });
    port.postMessage({ready:true,token});
  });
  chrome.runtime.onMessage.addListener((msg,sender,reply)=>{
    if(sender.id!==chrome.runtime.id)return;
    if(msg.type==="sitePermissionRemoved" && msg.origins?.includes(location.protocol+"//"+location.hostname+"/*")){
      enabled=false;begin(null);return;
    }
    if(msg.type==="endProof"){enabled=false;begin(null);reply({});return;}
    if(msg.type==="rewriteSelection"){const message=startRewrite();reply({message,opened:!!rewrite});return;}
    if(msg.type==="focusProof"){enable();pendingOpen=true;schedule(true);reply({message:field?"Checking this paragraph.":"Click into a draft to check it."});}
  });
  begin(active());
})();
