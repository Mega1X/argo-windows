// Argo Proof's page side on Windows, in a world of Argo's own in the top frame that the page can't see or reach.
// Windows has no extension engine, so this stands in for the few chrome.* calls the Mac's editor.js makes: a message
// waits in this world until Argo asks for the next one (argoProofBridge.next, run by Argo through the engine's
// DevTools), and Argo's answer comes back through argoProofBridge.answer. Nothing here talks to the page's own world.
// Argo puts editor.js and rewrite.js after this file, each given this world's `chrome` as its own.
(() => {
  if (globalThis.argoProofBridge) return;
  const outbox = [];
  const waiting = new Map();
  const listeners = [];
  const connects = [];
  let instruction = null;
  let wake = null;
  let ticket = 0;

  function post(entry) {
    const text = JSON.stringify(entry);
    if (wake) {
      const ready = wake;
      wake = null;
      ready(text);
    } else {
      outbox.push(text);
    }
  }

  // An http page has no crypto.randomUUID, which the editor names a held selection with: this world gets its own.
  if (!crypto.randomUUID) {
    Object.defineProperty(crypto, "randomUUID", {value: () =>
      [...crypto.getRandomValues(new Uint8Array(16))].map(byte => byte.toString(16).padStart(2, "0")).join("")});
  }

  const sender = {id: "argo-proof"};
  const popup = "argo-proof:popup.html";

  function event() {
    const taken = [];
    return {
      face: Object.freeze({addListener(listener) { taken.push(listener); }}),
      tell(...values) { for (const listener of [...taken]) listener(...values); }
    };
  }
  // The Mac's instruction port, whose other end is Argo's own window: what the editor says waits in `said`, and the
  // editor letting go of a selection Argo was offered tells Argo.
  function openInstruction() {
    const said = [];
    const toPage = event(), ended = event();
    const line = {said, offered: false, open: true, tell: toPage.tell, end() { if (line.open) { line.open = false; ended.tell(); } }};
    const port = Object.freeze({
      name: "argo-proof-instruction",
      sender: Object.freeze({id: sender.id, url: popup}),
      onMessage: toPage.face,
      onDisconnect: ended.face,
      postMessage(message) { if (line.open) said.push(message); },
      disconnect() {
        if (!line.open) return;
        line.open = false;
        if (line.offered && instruction === line) {
          instruction = null;
          post({id: ++ticket, message: {type: "instructionEnded"}});
        }
      }
    });
    for (const connect of connects) connect(port);
    return line;
  }
  globalThis.argoProofChrome = Object.freeze({
    extension: Object.freeze({inIncognitoContext: false}),
    runtime: Object.freeze({
      id: "argo-proof",
      sendMessage(message) {
        return new Promise((resolve, reject) => {
          const id = ++ticket;
          waiting.set(id, {resolve, reject});
          post({id, message});
        });
      },
      onMessage: Object.freeze({addListener(listener) { listeners.push(listener); }}),
      getURL(path) { return "argo-proof:" + path; },
      onConnect: Object.freeze({addListener(listener) { connects.push(listener); }})
    })
  });

  globalThis.argoProofBridge = Object.freeze({
    // The next message for Argo, as JSON text; waits until there is one.
    next() {
      if (outbox.length) return Promise.resolve(outbox.shift());
      return new Promise(resolve => { wake = resolve; });
    },
    // Argo's answer to message `id`.
    answer(id, reply) {
      const entry = waiting.get(id);
      if (!entry) return false;
      waiting.delete(id);
      entry.resolve(reply);
      return true;
    },
    // A command from Argo (focusProof, rewriteSelection, endProof), as the Mac's worker sends it: the editor's
    // answer as JSON text.
    command(type) {
      let answer = null;
      for (const listener of listeners) {
        listener({type}, sender, reply => { answer = reply ?? {}; });
      }
      return JSON.stringify(answer ?? {});
    },
    // Type or speak an instruction: the editor holds the selection and gives a token for it ({ready, token}), or says
    // why not ({error}). As the Mac's popup does, it starts the editor again first.
    instruct() {
      this.instructionEnd();
      globalThis.argoProofInstalled?.enable();
      const line = openInstruction();
      const first = line.said.shift() ?? {error: "This draft is unavailable."};
      if (first.ready && line.open) {
        line.offered = true;
        instruction = line;
      }
      return JSON.stringify(first);
    },
    // The instruction's style for the selection `token` names: only that identifier reaches the page.
    instructed(token, style) {
      const line = instruction;
      instruction = null;
      if (!line?.open) return JSON.stringify({error: "Selection expired. Select your words and try again."});
      line.offered = false;
      line.tell({token, style});
      return JSON.stringify(line.said.shift() ?? {error: "The selection changed."});
    },
    // Argo's window closed: the selection is let go.
    instructionEnd() {
      const line = instruction;
      instruction = null;
      line?.end();
      return true;
    }
  });

  // The Mac's highlight.css, which its worker inserts as the page's own style.
  try {
    const sheet = new CSSStyleSheet();
    sheet.replaceSync("::highlight(argo-proof-spelling) { text-decoration: underline wavy #ac7142; text-underline-offset: 0.18em; }");
    document.adoptedStyleSheets = [...document.adoptedStyleSheets, sheet];
  } catch { /* Without it, suggestions still show in the panel. */ }
})();
