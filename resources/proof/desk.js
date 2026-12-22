"use strict";

const draft = document.querySelector("#draft");
const check = document.querySelector("#check");
const undo = document.querySelector("#undo");
const example = document.querySelector("#example");
const statusLine = document.querySelector("#status");
const issues = document.querySelector("#issues");
let revision = 0;
let lastEdit;
let checking = false;
const limit = 8192;

function updateControls() {
  check.disabled = checking || !draft.value.trim() || draft.value.length > limit;
  example.hidden = draft.value.length > 0;
  undo.hidden = !lastEdit;
}
function invalidate() {
  revision += 1;
  checking = false;
  lastEdit = undefined;
  issues.replaceChildren();
  statusLine.textContent = draft.value.length > limit ? "Check up to 8,192 characters at a time."
    : draft.value.trim() ? "Ready to check." : "Your suggestions will appear here.";
  updateControls();
}
function applySuggestion(snapshot, issue, replacement) {
  if (draft.value !== snapshot || snapshot.slice(issue.start, issue.end) !== issue.text) return;
  draft.setRangeText(replacement, issue.start, issue.end, "select");
  invalidate();
  lastEdit = {before: snapshot, after: draft.value, start: issue.start, end: issue.end};
  draft.focus();
  runCheck();
}
function showIssue(snapshot, issue) {
  const row = document.createElement("li");
  const original = document.createElement("strong");
  original.textContent = issue.text;
  const detail = document.createElement("p");
  detail.textContent = issue.detail;
  row.append(original, detail);
  for (const replacement of issue.suggestions) {
    const button = document.createElement("button");
    button.type = "button";
    button.textContent = replacement || "Remove";
    button.setAttribute("aria-label", replacement ? "Replace “" + issue.text + "” with “" + replacement + "”" : "Remove “" + issue.text + "”");
    button.addEventListener("click", () => applySuggestion(snapshot, issue, replacement));
    row.append(button);
  }
  return row;
}
async function runCheck() {
  const snapshot = draft.value;
  if (!snapshot.trim() || snapshot.length > limit) return;
  const request = ++revision;
  checking = true;
  updateControls();
  issues.replaceChildren();
  statusLine.textContent = "Checking on this Mac…";
  try {
    const response = await chrome.runtime.sendMessage({type: "deskLint", text: snapshot, language: navigator.language});
    if (request !== revision || draft.value !== snapshot) return;
    if (!Array.isArray(response?.issues)) throw new Error("unavailable");
    const rows = response.issues.map(issue => showIssue(snapshot, issue));
    issues.replaceChildren(...rows);
    statusLine.textContent = rows.length ? rows.length + (rows.length === 1 ? " suggestion to review." : " suggestions to review.") : "No suggestions in this draft.";
  } catch {
    if (request === revision) statusLine.textContent = "The local checker is unavailable. Your draft is still here. Try again.";
  } finally {
    if (request === revision) { checking = false; updateControls(); }
  }
}
draft.addEventListener("input", invalidate);
draft.addEventListener("keydown", event => {
  if (event.key === "Enter" && (event.metaKey || event.ctrlKey) && !event.isComposing && !check.disabled) {
    event.preventDefault();
    runCheck();
  }
});
example.addEventListener("click", () => {
  if (draft.value) return;
  draft.value = "This is an test. We should of checked our draft.";
  invalidate();
  draft.focus();
  runCheck();
});
check.addEventListener("click", runCheck);
undo.addEventListener("click", () => {
  if (!lastEdit || draft.value !== lastEdit.after) return;
  const {before, start, end} = lastEdit;
  draft.value = before;
  invalidate();
  draft.focus();
  draft.setSelectionRange(start, end);
  runCheck();
});
window.addEventListener("pagehide", () => { draft.value = ""; invalidate(); });
invalidate();
