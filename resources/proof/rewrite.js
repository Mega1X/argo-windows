// Loaded in the extension's isolated world only when the owner invokes Fix just this.
(() => {
  if (globalThis.argoProofRewrite) return;
  const maxLength = 2048;
  const inlineBoundary = "br, hr, img, input, textarea, select, button, iframe, [contenteditable=false], [inert], [hidden], [aria-hidden=true], code, pre";
  const blocks = "p, li, div, blockquote, pre, h1, h2, h3, h4, h5, h6, td, th";
  // Each suggestion makes one narrowly defined edit and leaves the surrounding words intact.
  const styles = [
    {id:"warmer",label:"Make warmer", rules:[
      [/^(\s*)(send|share|review|confirm|reply|let me know|check|bring|tell me|provide|forward)\b/i,
        (_whole, space, verb) => space + "Please " + verb.toLowerCase()],
      [/^(\s*)can you\b/i, (_whole, space) => space + "Could you"]
    ]},
    {id:"shorter",label:"Make shorter", rules:[
      [/\bin order to\b/i,"to"], [/\bat this point in time\b/i,"now"],
      [/\bdue to the fact that\b/i,"because"], [/\bin the event that\b/i,"if"],
      [/\bin the near future\b/i,"soon"]
    ]},
    {id:"plain",label:"Use plain language", rules:[
      [/\bprior to\b/i,"before"], [/\bsubsequent to\b/i,"after"],
      [/\butilize\b/i,"use"], [/\butilized\b/i,"used"], [/\butilizes\b/i,"uses"],
      [/\bcommence\b/i,"start"]
    ]}
  ];
  const selection = e => e.getRootNode().getSelection?.() || window.getSelection();

  function selectedRuns(e, range) {
    const parent = node => node.nodeType === Node.ELEMENT_NODE ? node : node.parentElement;
    const start = parent(range.startContainer), end = parent(range.endContainer);
    if (!start || !end || !e.contains(start) || !e.contains(end)
        || start.closest(blocks) !== end.closest(blocks)
        || start.closest(inlineBoundary) || end.closest(inlineBoundary)) return null;
    const root = range.commonAncestorContainer;
    const runs = [];
    let length = 0, visited = 0;
    function visit(node) {
      if (++visited > 4096) return false;
      if (!range.intersectsNode(node)) return true;
      if (node.nodeType === Node.ELEMENT_NODE) {
        // A selection wholly inside the root can include an embedded widget or another block.
        if (node.matches(inlineBoundary) || (node !== root && node.matches(blocks))) return false;
        for (let child = node.firstChild; child; child = child.nextSibling) {
          if (!visit(child)) return false;
        }
      } else if (node.nodeType === Node.TEXT_NODE) {
        const from = node === range.startContainer ? range.startOffset : 0;
        const to = node === range.endContainer ? range.endOffset : node.length;
        if (to > from) {
          runs.push({node, from, to, offset:length});
          length += to - from;
        }
      }
      return length <= maxLength && runs.length <= 128;
    }
    return visit(root) && runs.length ? runs : null;
  }

  function capture(e) {
    if (!e) return null;
    if (!e.isContentEditable) {
      const from = e.selectionStart, to = e.selectionEnd;
      if (from == null || to == null || to <= from || to - from > maxLength) return null;
      const text = e.value.slice(from,to);
      return text.trim() ? {e,text,from,to,direction:e.selectionDirection} : null;
    }
    const sel = selection(e);
    if (!sel || sel.rangeCount !== 1 || sel.isCollapsed) return null;
    const range = sel.getRangeAt(0);
    const runs = selectedRuns(e,range);
    if (!runs) return null;
    const text = runs.map(r => r.node.substringData(r.from,r.to-r.from)).join("");
    if (!text.trim()) return null;
    const backward = sel.anchorNode === range.endContainer && sel.anchorOffset === range.endOffset;
    return {e,text,runs,range:range.cloneRange(),backward};
  }

  function current(s, allowUnfocusedSelection) {
    if (!s?.e.isConnected) return false;
    if (!s.runs) return s.e.selectionStart === s.from && s.e.selectionEnd === s.to
      && s.e.value.slice(s.from,s.to) === s.text;
    const live = selectedRuns(s.e,s.range);
    if (!live || live.length !== s.runs.length || !live.every((r,i) => r.node === s.runs[i].node
        && r.from === s.runs[i].from && r.to === s.runs[i].to
        && r.node.substringData(r.from,r.to-r.from) === s.text.slice(r.offset,r.offset+r.to-r.from))) return false;
    const sel = selection(s.e);
    if (allowUnfocusedSelection && (!sel?.rangeCount || sel.isCollapsed && !s.e.contains(sel.focusNode))) return true;
    if (!sel?.rangeCount || sel.isCollapsed) return false;
    const actual = sel.getRangeAt(0);
    return actual.compareBoundaryPoints(Range.START_TO_START,s.range) === 0
      && actual.compareBoundaryPoints(Range.END_TO_END,s.range) === 0;
  }

  function suggestion(text, style) {
    for (const [pattern, replace] of style.rules) {
      const match = pattern.exec(text);
      if (!match) continue;
      let value = typeof replace === "function" ? replace(...match) : replace;
      if (typeof replace === "string" && /^[A-Z]/.test(match[0])) {
        value = value[0].toUpperCase() + value.slice(1);
      }
      // Minimize the changed span. A word touching a link or a bold run keeps all
      // unaffected formatting, and Chromium records a single normal editing action.
      let from = 0, to = match[0].length, end = value.length;
      while (from < to && from < end && match[0][from] === value[from]) from++;
      while (to > from && end > from && match[0][to-1] === value[end-1]) { to--; end--; }
      return {from:match.index+from, to:match.index+to, value:value.slice(from,end),
        after:text.slice(0,match.index)+value+text.slice(match.index+match[0].length)};
    }
    return null;
  }

  function richTarget(s, edit) {
    // Replacing across style runs can flatten markup. Offer another selection instead.
    const run = s.runs.find(r => r.offset <= edit.from && r.offset+r.to-r.from >= edit.to);
    if (!run) return null;
    const range = document.createRange();
    range.setStart(run.node,run.from+edit.from-run.offset);
    range.setEnd(run.node,run.from+edit.to-run.offset);
    return range;
  }

  function apply(s, edit, validate) {
    if (!validate() || !current(s,true)) return false;
    const range = s.runs && richTarget(s,edit);
    if (s.runs && !range) return false;
    const changedNode=range?.startContainer;
    // Focusing may synchronously run page code and replace or invalidate the editor.
    s.e.focus({preventScroll:true});
    if (!validate() || !current(s,false)) return false;
    if (range) {
      const sel = selection(s.e); sel.removeAllRanges(); sel.addRange(range);
    } else s.e.setSelectionRange(s.from+edit.from,s.from+edit.to);
    const ok = edit.value ? document.execCommand("insertText",false,edit.value) : document.execCommand("delete");
    if (!ok || !s.e.isConnected) return ok;
    if (!s.runs) {
      if (s.e.value.slice(s.from,s.from+edit.after.length) === edit.after)
        s.e.setSelectionRange(s.from,s.from+edit.after.length,s.direction || "none");
      return true;
    }
    // Leave page-managed replacements alone. In a normal editing host restore the
    // original forward/backward selection over the new phrase, including its styling.
    const first=s.runs[0], last=s.runs[s.runs.length-1];
    if (first.node.isConnected && last.node.isConnected && s.e.contains(first.node) && s.e.contains(last.node)) {
      const end=last.to+(last.node===changedNode ? edit.after.length-s.text.length : 0);
      if (first.from<=first.node.length && end>=0 && end<=last.node.length) {
        const changed=document.createRange();
        changed.setStart(first.node,first.from); changed.setEnd(last.node,end);
        if (changed.toString()===edit.after) {
          const sel=selection(s.e);
          if (s.backward) sel.setBaseAndExtent(last.node,end,first.node,first.from);
          else { sel.removeAllRanges(); sel.addRange(changed); }
        }
      }
    }
    return true;
  }

  globalThis.argoProofRewrite = {styles,capture,current,suggestion,richTarget,apply};
})();
