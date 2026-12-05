// Script Lab in the browser (WP-15, docs/SCRIPT_LAB_WEB.md): the page around the editor. Loads the Script Lab
// program (bridge.js: pinglyscript.js/.wasm next to this file) and the editor (editor.js), then wires the buttons.
// Nothing leaves the browser: the script is kept in this browser's localStorage and downloaded as a file on request.
import { loadPinglyScript } from './bridge.js';
import { createEditor } from './editor.js';
import { TASKS, MAX_SOURCE, MODELS, DEFAULT_MODEL, buildPrompt, isCodeTask, extractCode, askAnthropic, askAndCheck, changedLines } from './aihelp.js';

const STORE = 'pinglymotion-scriptlab';
// AI help (WP-22): the visitor's own Anthropic key and choices. Kept in this tab only (sessionStorage), or on this
// device (localStorage) when the visitor ticks "Remember". Never in STORE, never in a file, never sent anywhere but Anthropic.
const AI_STORE = 'pinglymotion-scriptlab-ai';
const STARTER = `default
{
    state_entry()
    {
        llOwnerSay("Hello, Avatar!");
    }

    touch_start(integer total_number)
    {
        llSay(0, "Touched.");
    }
}
`;
const $ = (id) => document.getElementById(id);
const els = {
  example: $('example'), fresh: $('new'), open: $('open-file'), download: $('download'), copy: $('copy'), name: $('name'),
  editor: $('editor'), check: $('check'), run: $('run'), rlv: $('rlv'), seconds: $('seconds'), mode: $('mode'), test: $('test'),
  testBox: $('test-box'), status: $('status'), findings: $('findings'), findingsEmpty: $('findings-empty'),
  log: $('log'), logInfo: $('log-info'), balances: $('balances'),
  aiBox: $('ai-box'), aiTask: $('ai-task'), aiWish: $('ai-wish'), aiWishLabel: $('ai-wish-label'), aiCopy: $('ai-copy'),
  aiPaste: $('ai-paste'), aiPasteCheck: $('ai-paste-check'), aiConsent: $('ai-consent'), aiKey: $('ai-key'),
  aiRemember: $('ai-remember'), aiModel: $('ai-model'), aiAsk: $('ai-ask'), aiStop: $('ai-stop'), aiForget: $('ai-forget'),
  aiStatus: $('ai-status'), aiAnswer: $('ai-answer'), aiText: $('ai-text'), aiResult: $('ai-result'),
  aiResultLine: $('ai-result-line'), aiLabel: $('ai-label'), aiFindings: $('ai-findings'), aiUse: $('ai-use'),
};

let lab = null;
let editor = null;

function say(text) { els.status.textContent = text; }

// the file name the program and the download use: letters, digits, space, - _ . only, ending in .lsl, or in .luau
// or .slua for an SLua script (WP-20 part 3: the program checks and runs those as SLua)
export function cleanName(raw) {
  let name = String(raw || '').replace(/[^\w .-]/g, '').replace(/^[ .]+/, '').trim().slice(0, 64);
  if (!name) name = 'script.lsl';
  if (!/\.(lsl|luau|slua)$/i.test(name)) name = `${name.replace(/\.+$/, '')}.lsl`.slice(-64);
  return name;
}

function load() {
  try { return JSON.parse(localStorage.getItem(STORE)) || {}; } catch { return {}; }
}
function save() {
  if (!editor) return;
  const state = { name: els.name.value, source: editor.getText(), seconds: els.seconds.value, mode: els.mode.value, test: els.test.value };
  try { localStorage.setItem(STORE, JSON.stringify(state)); } catch { /* storage full or blocked: keep working */ }
}

function findingsOf(answer) {
  const result = answer.result || {};
  if (Array.isArray(result.files)) return result.files.flatMap((f) => f.findings || []);
  return result.findings || [];
}

function showFindings(findings, emptyText) {
  els.findings.textContent = '';
  els.findingsEmpty.hidden = findings.length > 0;
  els.findingsEmpty.textContent = emptyText;
  for (const f of findings) {
    const li = document.createElement('li');
    const button = document.createElement('button');
    button.type = 'button';
    const sev = document.createElement('span');
    sev.className = `lab-sev ${f.severity === 'error' ? 'error' : 'warning'}`;
    sev.textContent = f.severity === 'error' ? '✖ Error' : '▲ Warning';
    const where = document.createElement('span');
    where.className = 'lab-where';
    where.textContent = f.line ? `line ${f.line}${f.column ? `:${f.column}` : ''}` : '';
    const text = document.createElement('span');
    text.textContent = `${f.message} `;
    const code = document.createElement('span');
    code.className = 'lab-code';
    code.textContent = f.code || '';
    text.append(code);
    button.append(sev, where, text);
    if (f.line) {
      button.setAttribute('aria-label', `${sev.textContent} on line ${f.line}: ${f.message}. Go to the line.`);
      button.addEventListener('click', () => editor.goTo(f.line, f.column || 1));
    }
    li.append(button);
    els.findings.append(li);
  }
  editor.showFindings(findings.filter((f) => f.line));
}

function checkText(text) {
  if (!lab) return [];
  const answer = lab.ask({ op: 'check', name: cleanName(els.name.value), source: text });
  return answer.ok ? findingsOf(answer) : [];
}

function count(findings) {
  const errors = findings.filter((f) => f.severity === 'error').length;
  const warnings = findings.length - errors;
  return `${errors} error${errors === 1 ? '' : 's'}, ${warnings} warning${warnings === 1 ? '' : 's'}`;
}

function doCheck() {
  const answer = lab.ask({ op: 'check', name: cleanName(els.name.value), source: editor.getText(), mode: els.mode.value });
  if (!answer.ok) { say(`The check could not run: ${answer.error || 'unknown problem'}`); return; }
  const findings = findingsOf(answer);
  showFindings(findings, 'No errors or warnings.');
  say(answer.result.passed ? `Check passed: ${count(findings)}.` : `Check found problems: ${count(findings)}.`);
}

// the RLV lines the script sends with llOwnerSay("@..."), checked against the chosen viewer
function doRlv() {
  const answer = lab.ask({ op: 'rlv', name: cleanName(els.name.value), source: editor.getText(), mode: els.mode.value });
  if (!answer.ok) { say(`The RLV check could not run: ${answer.error || 'unknown problem'}`); return; }
  const findings = findingsOf(answer);
  showFindings(findings, 'No problems in the RLV lines.');
  const viewer = els.mode.value === 'rlv' ? 'RLV (Marine)' : 'RLVa (Firestorm)';
  say(`${answer.result.passed ? 'RLV check passed' : 'RLV check found problems'} for ${viewer}: ${count(findings)}.`);
}

// one log entry as one line: time, type, then what it holds
export function logLine(entry) {
  const t = typeof entry.t === 'number' ? entry.t.toFixed(2).padStart(8) : '        ';
  const rest = { ...entry };
  delete rest.t;
  delete rest.type;
  const main = rest.text ?? rest.message ?? rest.name;
  if (rest.text !== undefined) delete rest.text; else if (rest.message !== undefined) delete rest.message; else delete rest.name;
  const extra = Object.entries(rest).map(([k, v]) => `${k}=${typeof v === 'object' ? JSON.stringify(v) : v}`).join(' ');
  return `${t}s  ${String(entry.type || '').padEnd(12)} ${main !== undefined ? main : ''}${extra ? `  (${extra})` : ''}`;
}

function showBalances(balances) {
  els.balances.textContent = '';
  const list = Array.isArray(balances) ? balances : [];
  els.balances.hidden = list.length === 0;
  for (const b of list) {
    const row = document.createElement('div');
    const dt = document.createElement('dt');
    dt.textContent = `${b.name || b.key} (simulated L$)`;
    const dd = document.createElement('dd');
    dd.textContent = `L$${b.balance}`;
    row.append(dt, dd);
    els.balances.append(row);
  }
}

function readTest() {
  const text = els.test.value.trim();
  if (!text) return { test: undefined };
  try {
    const test = JSON.parse(text);
    if (typeof test !== 'object' || test === null || Array.isArray(test)) return { problem: 'The test file must be a JSON object, { ... }.' };
    return { test };
  } catch (e) {
    return { problem: `The test file is not valid JSON: ${e.message}` };
  }
}

function doRun() {
  const { test, problem } = readTest();
  if (problem) { els.testBox.open = true; say(problem); els.test.focus(); return; }
  const seconds = Math.min(Math.max(Number(els.seconds.value) || 10, 1), 3600);
  const request = { op: 'run', name: cleanName(els.name.value), source: editor.getText(), seconds, mode: els.mode.value };
  if (test) request.test = test;
  say('Running…');
  const answer = lab.ask(request);
  if (!answer.ok) { say(`The run could not start: ${answer.error || 'unknown problem'}`); return; }
  const result = answer.result;
  const findings = findingsOf(answer);
  showFindings(findings, 'No errors or warnings.');
  const log = result.answer?.log || [];
  const ran = Boolean(result.answer);
  els.log.hidden = !ran;
  els.log.textContent = log.map(logLine).join('\n');
  showBalances(result.answer?.balances);
  // the figure (figure.js, WP-28) replays the animations of this run
  document.dispatchEvent(new CustomEvent('scriptlab:run', { detail: result.answer || null }));
  if (!ran) {
    els.logInfo.textContent = 'The script did not run: fix the errors above first.';
  } else {
    const cut = result.answer.log_cut_after;
    const end = typeof result.answer.time === 'number' ? ` up to ${result.answer.time.toFixed(2)} simulated seconds` : '';
    els.logInfo.textContent = cut
      ? `${log.length} log lines${end}. The log was cut after ${cut} lines: it was too long.`
      : `${log.length} log lines${end}, the whole log.`;
  }
  const expects = result.expects ? ` Expectations: ${result.expects_passed} of ${result.expects} passed.` : '';
  say(`${result.passed ? 'Run finished' : 'Run finished with problems'}: ${count(findings)}.${expects} This is a simulation, not Second Life.`);
}

function setText(text, name) {
  editor.setText(text);
  if (name) els.name.value = cleanName(name);
  showFindings([], 'Press Check or Run to see errors and warnings here.');
  els.log.hidden = true;
  els.log.textContent = '';
  els.balances.hidden = true;
  els.logInfo.textContent = 'Press Run to see what the script does, line by line.';
  save();
  document.dispatchEvent(new CustomEvent('scriptlab:reset'));
  editor.relint();
}

// ---- AI help (WP-22, docs/SCRIPT_LAB_WEB.md "AI help") ----
let aiPending = null; // the script of the last AI answer, offered by "Use this script"
let aiAbort = null;

function aiSay(text) { els.aiStatus.textContent = text; }

function aiLoad() {
  for (const store of [sessionStorage, localStorage]) {
    try {
      const kept = JSON.parse(store.getItem(AI_STORE));
      if (kept && typeof kept === 'object') return { ...kept, remember: store === localStorage };
    } catch { /* blocked or broken: start empty */ }
  }
  return {};
}

function aiSave() {
  const state = { key: els.aiKey.value.trim(), consent: els.aiConsent.checked, model: els.aiModel.value, task: els.aiTask.value };
  try {
    // only one place holds the key: this tab, or this device when "Remember" is ticked
    sessionStorage.removeItem(AI_STORE);
    localStorage.removeItem(AI_STORE);
    (els.aiRemember.checked ? localStorage : sessionStorage).setItem(AI_STORE, JSON.stringify(state));
  } catch { /* storage blocked: the key stays in the field until the tab closes */ }
}

function aiForget() {
  try { sessionStorage.removeItem(AI_STORE); localStorage.removeItem(AI_STORE); } catch { /* nothing kept */ }
  els.aiKey.value = '';
  els.aiRemember.checked = false;
  els.aiConsent.checked = false;
  aiReady();
  aiSay('The key is forgotten: it is no longer kept in this browser.');
}

function aiReady() {
  els.aiWishLabel.hidden = els.aiTask.value !== 'write';
  els.aiAsk.disabled = Boolean(aiAbort) || !els.aiConsent.checked || !els.aiKey.value.trim();
}

function aiCurrentFindings() {
  const answer = lab.ask({ op: 'check', name: cleanName(els.name.value), source: editor.getText(), mode: els.mode.value });
  return answer.ok ? findingsOf(answer) : [];
}

function aiPrompt() {
  const task = els.aiTask.value;
  const source = editor.getText();
  if (source.length > MAX_SOURCE) return { problem: `The script is larger than ${MAX_SOURCE / 1024} KB, so it is not sent to an AI.` };
  if (task === 'write' && !els.aiWish.value.trim()) { els.aiWish.focus(); return { problem: 'Describe the script you want first.' }; }
  const findings = task === 'write' ? [] : aiCurrentFindings();
  if (task === 'explain' && findings.length === 0) return { problem: 'Script Lab found no errors or warnings to explain. Choose "Explain what the script does" instead.' };
  return { task, prompt: buildPrompt({ task, name: cleanName(els.name.value), source, findings, request: els.aiWish.value }) };
}

function aiShowFindings(findings) {
  els.aiFindings.textContent = '';
  for (const f of findings) {
    const li = document.createElement('li');
    const row = document.createElement('div');
    row.className = 'lab-ai-finding';
    const sev = document.createElement('span');
    sev.className = `lab-sev ${f.severity === 'error' ? 'error' : 'warning'}`;
    sev.textContent = f.severity === 'error' ? '✖ Error' : '▲ Warning';
    const where = document.createElement('span');
    where.className = 'lab-where';
    where.textContent = f.line ? `line ${f.line}` : '';
    const text = document.createElement('span');
    text.textContent = f.message;
    row.append(sev, where, text);
    li.append(row);
    els.aiFindings.append(li);
  }
}

// Shows an AI answer (always as plain text, never as HTML) and, for a script, what Script Lab found in it.
function aiShow(result, task) {
  els.aiAnswer.hidden = false;
  els.aiLabel.hidden = false;
  els.aiText.textContent = result.text;
  aiPending = null;
  if (!isCodeTask(task) || result.code === null) {
    els.aiResult.hidden = !isCodeTask(task);
    if (isCodeTask(task)) {
      els.aiResultLine.textContent = 'The answer holds no script in an ```lsl code block, so there is nothing to use.';
      els.aiFindings.textContent = '';
      els.aiUse.hidden = true;
    }
    return;
  }
  const errors = result.findings.filter((f) => f.severity === 'error').length;
  const warnings = result.findings.length - errors;
  const tries = result.rounds > 1 ? ` after ${result.rounds} tries` : '';
  const changed = changedLines(editor.getText(), result.code);
  els.aiResult.hidden = false;
  aiShowFindings(result.findings);
  if (errors === 0) {
    aiPending = result.code.endsWith('\n') ? result.code : `${result.code}\n`;
    els.aiUse.hidden = false;
    els.aiResultLine.textContent = `Script Lab checked the AI's script${tries}: no errors, ${warnings} warning${warnings === 1 ? '' : 's'}. ${changed} line${changed === 1 ? '' : 's'} differ from your script. "Use this script" puts it in the editor (Ctrl+Z takes it back).`;
  } else {
    els.aiUse.hidden = true;
    els.aiResultLine.textContent = `Script Lab still finds ${errors} error${errors === 1 ? '' : 's'} in the AI's script${tries}, so it is not offered. Ask again, or fix it yourself from the answer above.`;
  }
}

function aiCheck(code) {
  const answer = lab.ask({ op: 'check', name: cleanName(els.name.value), source: code, mode: els.mode.value });
  return answer.ok ? findingsOf(answer) : [{ severity: 'error', message: answer.error || 'The check could not run.' }];
}

async function aiCopyQuestion() {
  const { task, prompt, problem } = aiPrompt();
  if (problem) { aiSay(problem); return; }
  try {
    await navigator.clipboard.writeText(prompt);
    aiSay(`Question copied (${TASKS[task].label.toLowerCase()}). Paste it into your AI chat, then paste its answer below.`);
  } catch {
    els.aiAnswer.hidden = false;
    els.aiResult.hidden = true;
    els.aiLabel.hidden = true;
    els.aiText.textContent = prompt;
    aiSay('Copying is blocked in this browser: the question is shown below; select it and press Ctrl+C.');
  }
}

function aiCheckPasted() {
  const text = els.aiPaste.value.trim();
  if (!text) { aiSay('Paste the AI\'s answer first.'); els.aiPaste.focus(); return; }
  const code = extractCode(text);
  const task = code === null && !isCodeTask(els.aiTask.value) ? els.aiTask.value : 'fix';
  aiShow({ text, code, findings: code === null ? [] : aiCheck(code), rounds: 1 }, task);
  aiSay(code === null ? 'The pasted answer holds no script to check.' : 'The pasted answer was checked in Script Lab.');
}

async function aiAskNow() {
  if (!els.aiConsent.checked) { aiSay('Tick that you agree first: your script is sent to Anthropic.'); return; }
  const { task, prompt, problem } = aiPrompt();
  if (problem) { aiSay(problem); return; }
  aiSave();
  aiAbort = new AbortController();
  const signal = aiAbort.signal;
  els.aiStop.hidden = false;
  aiReady();
  try {
    const model = MODELS.includes(els.aiModel.value) ? els.aiModel.value : DEFAULT_MODEL;
    const ask = (messages) => askAnthropic({ key: els.aiKey.value, model, messages, signal });
    const result = await askAndCheck({
      ask, check: aiCheck, prompt, task,
      onRound: (round) => aiSay(round === 1 ? 'Asking Anthropic…' : `Script Lab found errors; the AI tries again (try ${round} of 3)…`),
    });
    aiShow(result, task);
    aiSay(result.truncated ? 'The answer was cut off: it was too long.' : 'The AI answered.');
  } catch (e) {
    aiSay(e.message);
  } finally {
    aiAbort = null;
    els.aiStop.hidden = true;
    aiReady();
  }
}

function wireAi() {
  const kept = aiLoad();
  if (typeof kept.key === 'string') els.aiKey.value = kept.key;
  els.aiRemember.checked = Boolean(kept.remember && kept.key);
  els.aiConsent.checked = Boolean(kept.consent);
  if (MODELS.includes(kept.model)) els.aiModel.value = kept.model;
  if (TASKS[kept.task]) els.aiTask.value = kept.task;
  aiReady();
  els.aiTask.addEventListener('change', () => { aiReady(); aiSave(); });
  els.aiKey.addEventListener('input', aiReady);
  els.aiKey.addEventListener('change', aiSave);
  els.aiConsent.addEventListener('change', () => { aiReady(); aiSave(); });
  els.aiRemember.addEventListener('change', aiSave);
  els.aiModel.addEventListener('change', aiSave);
  els.aiCopy.addEventListener('click', aiCopyQuestion);
  els.aiPasteCheck.addEventListener('click', aiCheckPasted);
  els.aiAsk.addEventListener('click', aiAskNow);
  els.aiStop.addEventListener('click', () => { if (aiAbort) aiAbort.abort(); });
  els.aiForget.addEventListener('click', aiForget);
  els.aiUse.addEventListener('click', () => {
    if (aiPending === null) return;
    editor.view.dispatch({ changes: { from: 0, to: editor.view.state.doc.length, insert: aiPending } });
    aiPending = null;
    els.aiUse.hidden = true;
    save();
    doCheck();
    aiSay('The AI\'s script is in the editor. Ctrl+Z takes it back. Test it in Second Life too.');
  });
}

function wire() {
  els.check.addEventListener('click', doCheck);
  els.run.addEventListener('click', doRun);
  els.rlv.addEventListener('click', doRlv);
  els.fresh.addEventListener('click', () => { setText(STARTER, 'script.lsl'); say('New script.'); editor.focus(); });
  els.example.addEventListener('change', () => {
    const option = els.example.selectedOptions[0];
    if (!option || !option.value) return;
    setText(option.dataset.source, option.value);
    say(`Example ${option.value} opened.`);
    els.example.value = '';
  });
  els.open.addEventListener('change', async () => {
    const file = els.open.files[0];
    els.open.value = '';
    if (!file) return;
    if (file.size > 1024 * 1024) { say('That file is larger than 1 MB, so it is not an LSL script Script Lab can open.'); return; }
    setText(await file.text(), file.name);
    say(`${cleanName(file.name)} opened.`);
  });
  els.download.addEventListener('click', () => {
    const name = cleanName(els.name.value);
    const url = URL.createObjectURL(new Blob([editor.getText()], { type: 'text/plain;charset=utf-8' }));
    const a = document.createElement('a');
    a.href = url;
    a.download = name;
    document.body.append(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
    say(`${name} downloaded.`);
  });
  els.copy.addEventListener('click', async () => {
    try { await navigator.clipboard.writeText(editor.getText()); say('Script copied.'); } catch { say('Copying is blocked in this browser: select the text and press Ctrl+C.'); }
  });
  els.name.addEventListener('change', () => { els.name.value = cleanName(els.name.value); save(); });
  for (const el of [els.seconds, els.mode, els.test]) el.addEventListener('change', save);
  document.addEventListener('keydown', (e) => {
    if ((e.ctrlKey || e.metaKey) && e.key === 'Enter') { e.preventDefault(); if (e.shiftKey) doCheck(); else doRun(); }
  });
}

async function start() {
  const kept = load();
  if (kept.name) els.name.value = cleanName(kept.name);
  if (kept.seconds) els.seconds.value = kept.seconds;
  if (kept.mode === 'rlv' || kept.mode === 'rlva') els.mode.value = kept.mode;
  if (kept.test) { els.test.value = kept.test; els.testBox.open = true; }
  try {
    lab = await loadPinglyScript('.');
  } catch (e) {
    $('loading').textContent = `Script Lab could not be loaded in this browser: ${e.message}. It needs WebAssembly (any current browser).`;
    els.editor.removeAttribute('aria-busy');
    return;
  }
  const names = lab.ask({ op: 'names' }).names || {};
  els.editor.textContent = '';
  editor = createEditor({
    parent: els.editor,
    doc: typeof kept.source === 'string' ? kept.source : STARTER,
    ask: (r) => lab.ask(r),
    names,
    check: checkText,
    onChange: () => { clearTimeout(start.timer); start.timer = setTimeout(save, 400); },
    mode: () => els.mode.value,
    label: 'LSL script',
  });
  els.editor.removeAttribute('aria-busy');
  window.scriptLabEditor = editor; // for the page test (tools/web/scriptlab/page_test.mjs)
  for (const ex of lab.ask({ op: 'examples' }).examples || []) {
    const option = document.createElement('option');
    option.value = ex.name;
    option.textContent = ex.name;
    option.dataset.source = ex.source;
    els.example.append(option);
  }
  const version = lab.ask({ op: 'version' }).result?.version;
  els.check.disabled = false;
  els.run.disabled = false;
  els.rlv.disabled = false;
  wire();
  wireAi();
  window.addEventListener('pagehide', save);
  document.body.dataset.ready = 'true';
  say(`Script Lab is ready${version ? ` (version ${version})` : ''}.`);
}

start();
