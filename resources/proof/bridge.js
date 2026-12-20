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

  const sender = {id: "argo-proof"};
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
      // The Mac's popup instruction port: Windows has no popup.
      onConnect: Object.freeze({addListener() {}})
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
    }
  });

  // The Mac's highlight.css, which its worker inserts as the page's own style.
  try {
    const sheet = new CSSStyleSheet();
    sheet.replaceSync("::highlight(argo-proof-spelling) { text-decoration: underline wavy #ac7142; text-underline-offset: 0.18em; }");
    document.adoptedStyleSheets = [...document.adoptedStyleSheets, sheet];
  } catch { /* Without it, suggestions still show in the panel. */ }
})();
