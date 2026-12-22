// Runs in Argo Proof's extension popup. Only a validated style identifier leaves it.
(() => {
  const localLanguage = "en-US";
  const rules = [
    ["warmer", /^(?:make (?:it|this|this sentence|the selection) (?:sound )?)?(?:warmer|friendlier|more friendly|more polite)$/],
    ["shorter", /^(?:(?:make (?:it|this|this sentence|the selection) )?(?:shorter|more concise)|shorten (?:it|this|this sentence|the selection))$/],
    ["plain", /^(?:use (?:plain|simpler) language|simplify (?:it|this|this sentence|the selection)|make (?:it|this|this sentence|the selection) (?:simpler|clearer))$/]
  ];

  function styleFor(text) {
    if (typeof text !== "string" || text.length > 160) return null;
    const words = text.toLowerCase().trim().replace(/[.,!?:;]+\s*$/,"")
      .replace(/^please\s+/,"").replace(/\s+/g," ")
      .replace(/(?:\s*[,;—-]\s*|\s+(?:and\s+)?)(?:please )?(?:keep|preserve) (?:the |all )?(?:dates?|names?|numbers?|meaning|formatting)(?: (?:and )?(?:the )?(?:dates?|names?|numbers?|meaning|formatting))*(?: unchanged| intact)?$/,"")
      .replace(/[,;—-]$/,"").trim();
    return rules.find(([,match])=>match.test(words))?.[0] || null;
  }

  function recognizer() {
    return globalThis.SpeechRecognition || globalThis.webkitSpeechRecognition;
  }

  async function availability(Recognition = recognizer()) {
    if (!Recognition || typeof Recognition.available !== "function" || !("processLocally" in Recognition.prototype))
      return "unsupported";
    try {
      return await Recognition.available({langs:[localLanguage],processLocally:true,quality:"command"});
    } catch { return "unavailable"; }
  }

  // The popup calls this only for a real button press after local availability
  // succeeds. If the model disappears, the native API fails without using a server.
  function listen(onWords,onEnd,Recognition = recognizer()) {
    if (!Recognition || !("processLocally" in Recognition.prototype)) throw Error("Local speech unavailable");
    const speech = new Recognition();
    speech.processLocally = true;
    if (speech.processLocally !== true) throw Error("Local speech unavailable");
    speech.lang = localLanguage;
    speech.continuous = false;
    speech.interimResults = false;
    speech.maxAlternatives = 1;
    let finished = false, timer;
    function finish(reason) {
      if (finished) return;
      finished=true; clearTimeout(timer);
      speech.onresult=null; speech.onend=null; speech.onerror=null;
      try { speech.abort(); } catch { /* Already stopped by the recognizer. */ }
      onEnd(reason);
    }
    speech.onerror = () => finish("Speech stopped. Type your instruction or try again.");
    speech.onend = () => finish("");
    speech.onresult = event => {
      const result=event.results[event.resultIndex];
      if (!finished && result?.isFinal) {
        onWords(String(result[0]?.transcript || "").slice(0,160));
        finish("Review your instruction, then choose Preview.");
      }
    };
    try { speech.start(); }
    catch { finish("Local speech could not start. Type your instruction."); throw Error("Local speech unavailable"); }
    if (!finished) timer=setTimeout(()=>finish("Listening ended. Type your instruction or try again."),15000);
    return () => finish("");
  }

  function canInstall(Recognition = recognizer()) {
    return !!Recognition && "processLocally" in Recognition.prototype && typeof Recognition.install==="function";
  }
  function install(Recognition = recognizer()) {
    if (!canInstall(Recognition)) return Promise.resolve(false);
    return Recognition.install({langs:[localLanguage],processLocally:true,quality:"command"});
  }
  globalThis.ArgoProofInstruction = {styleFor,availability,canInstall,install,listen};
})();
