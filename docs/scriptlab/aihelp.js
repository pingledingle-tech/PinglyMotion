// AI help on the Script Lab page (WP-22, docs/SCRIPT_LAB_WEB.md, "AI help"). Two ways, both chosen by the visitor:
//  1. "Copy for your AI": the page writes a ready question (task, script, Script Lab's findings) that the visitor pastes
//     into any AI chat they use. The AI's answer is pasted back and checked here. Nothing is sent by the page.
//  2. "Ask with your own key": the visitor's own Anthropic API key is used straight from this browser to Anthropic's
//     API (api.anthropic.com, the only address the page's Content-Security-Policy lets it reach). Nothing goes through
//     PinglyMotion: there is no server of ours. Sent only after the visitor ticks that they agree.
// Every script an AI writes is checked by Script Lab (the same code as pinglyscript) before the page offers it, and
// when it has errors the AI gets the findings back and tries again, at most MAX_ROUNDS times in all.
// This file holds no page code, so it can be tested in Node (tools/web/scriptlab/aihelp_test.mjs).

export const ANTHROPIC_URL = 'https://api.anthropic.com/v1/messages';
export const API_VERSION = '2026-10-21';
export const DEFAULT_MODEL = 'claude-opus-5-5';
export const MODELS = ['claude-opus-5-5', 'claude-sonnet-5-5', 'claude-haiku-5-5'];
const FALLBACK_MODELS = ['claude-opus-5-5', 'claude-sonnet-5-5'];
export const MAX_ROUNDS = 3;
export const MAX_SOURCE = 64 * 1024; // a script larger than 64 KB is not sent (Second Life's own limit for a script's memory)

export const TASKS = {
  explain: { label: 'Explain the errors', code: false },
  fix: { label: 'Fix the script', code: true },
  describe: { label: 'Explain what the script does', code: false },
  write: { label: 'Write a script from my description', code: true },
};

const RULES = [
  'You help someone write Second Life scripts in LSL (Linden Scripting Language). Use plain, short words: the reader may be new to scripting.',
  'Write only LSL that runs in Second Life. Do not use SLua, OSSL or functions that do not exist in LSL.',
  'Never put passwords, keys, personal data or web addresses of real people in a script.',
  'Script Lab, a simulator that runs the same checks as the Pingly LSL/RLV Script Checker, checks your script after you answer. A pass there is a result in a simulation, not in Second Life.',
];

export function isCodeTask(task) { return Boolean(TASKS[task]?.code); }

function findingLines(findings) {
  if (!findings || findings.length === 0) return 'Script Lab found no errors or warnings.';
  return findings.map((f) => {
    const where = f.line ? `line ${f.line}${f.column ? `:${f.column}` : ''}: ` : '';
    return `- ${f.severity === 'error' ? 'error' : 'warning'} ${where}${f.message}${f.code ? ` (${f.code})` : ''}`;
  }).join('\n');
}

function fence(text) {
  // a fence longer than any run of backticks inside the script, so the script cannot end it early
  const longest = Math.max(2, ...(String(text).match(/`+/g) || []).map((s) => s.length));
  const ticks = '`'.repeat(longest + 1);
  return `${ticks}lsl\n${text}\n${ticks}`;
}

// The question for the AI: one text, the same for "Copy for your AI" and for the visitor's own key.
export function buildPrompt({ task, name = 'script.lsl', source = '', findings = [], request = '' }) {
  if (!TASKS[task]) throw new Error(`unknown task ${task}`);
  const parts = [RULES.join('\n')];
  if (task === 'write') {
    parts.push(`Write one LSL script that does this:\n${String(request).trim() || '(no description given)'}`);
    if (String(source).trim()) parts.push(`The script that is open now (${name}) may help; change it or start again:\n${fence(source)}`);
  } else {
    parts.push(`The script ${name}:\n${fence(source)}`);
    parts.push(`What Script Lab found:\n${findingLines(findings)}`);
    if (task === 'explain') parts.push('Explain each error and warning above in plain words: what it means and how to fix it. Do not write the whole script again.');
    if (task === 'fix') parts.push('Fix every error (and the warnings where that is safe) without changing what the script does.');
    if (task === 'describe') parts.push('Explain what this script does, step by step, for a beginner. Do not write the whole script again.');
  }
  if (isCodeTask(task)) {
    parts.push('Answer with the whole script in one ```lsl code block, then at most three short lines on what you did. Mark nothing else as code.');
  }
  return parts.join('\n\n');
}

// The follow-up when the AI's script did not pass the check.
export function buildRetry(findings) {
  return `Script Lab checked your script and found these problems:\n${findingLines(findings)}\n\nFix them and answer again with the whole script in one \`\`\`lsl code block.`;
}

// The script in an AI answer: the first ```lsl (or ``` with no language) block; a whole answer that looks like a
// script (it has a default state) when there is no block. null when there is none.
export function extractCode(text) {
  const s = String(text || '');
  const block = /(`{3,})[ \t]*([A-Za-z0-9_+-]*)[^\n]*\n([\s\S]*?)\n?\1/g;
  let first = null;
  for (let m = block.exec(s); m; m = block.exec(s)) {
    const lang = m[2].toLowerCase();
    if (lang === 'lsl' || lang === 'lsl2') return m[3];
    if (first === null && (lang === '' || lang === 'c' || lang === 'cpp')) first = m[3];
  }
  if (first !== null) return first;
  if (/^\s*(?:[\s\S]*\n)?\s*default\s*\{/.test(s) && !/```/.test(s)) return s.trim();
  return null;
}

// A short, safe message for a failed request: never the key, never HTML.
export function errorMessage(status, body) {
  const kind = body?.error?.type || '';
  const raw = typeof body?.error?.message === 'string' ? body.error.message : '';
  const detail = raw.replace(/sk-ant-[A-Za-z0-9_-]+/g, '[key]').replace(/[<>]/g, '').slice(0, 300);
  if (status === 401 || kind === 'authentication_error') return 'Anthropic refused the key. Check that you pasted the whole key.';
  if (status === 403 || kind === 'permission_error') return 'This key may not use that model.';
  if (status === 404 || kind === 'not_found_error') return 'Anthropic does not know that model name.';
  if (status === 429 || kind === 'rate_limit_error') return 'Too many questions for this key right now, or its spending limit is reached. Wait a little and try again.';
  if (status === 529 || kind === 'overloaded_error') return 'Anthropic is busy right now. Try again in a minute.';
  if (status === 400 && /credit|balance|billing/i.test(detail)) return 'The key has no credit left. Add credit in your Anthropic account.';
  return `Anthropic answered with an error${status ? ` (${status})` : ''}${detail ? `: ${detail}` : '.'}`;
}

// One request to Anthropic's Messages API, straight from the browser with the visitor's own key.
// messages: [{ role: 'user'|'assistant', content: '...' }]. Returns the answer's text.
export async function askAnthropic({ key, model = DEFAULT_MODEL, messages, fetchFn = globalThis.fetch, signal }) {
  if (!key || !/^sk-ant-[A-Za-z0-9_-]{8,}$/.test(key.trim())) throw new Error('That does not look like an Anthropic API key (it starts with sk-ant-).');
  const chosen = MODELS.includes(model) ? model : DEFAULT_MODEL;
  const body = { model: chosen, max_tokens: 16000, messages };
  const headers = {
    'content-type': 'application/json',
    'x-api-key': key.trim(),
    'anthropic-version': API_VERSION,
    // Anthropic's own switch for calls from a web page: the visitor's key is in their own browser, never on a server
    'anthropic-dangerous-direct-browser-access': 'true',
  };
  if (FALLBACK_MODELS.includes(chosen)) {
    // when a safety check declines a harmless script question, Anthropic answers with a fitting model instead
    body.fallbacks = 'default';
    headers['anthropic-beta'] = 'server-side-fallback-2026-07-01';
  }
  let response;
  try {
    response = await fetchFn(ANTHROPIC_URL, {
      method: 'POST', headers, body: JSON.stringify(body), signal,
      credentials: 'omit', referrerPolicy: 'no-referrer', cache: 'no-store',
    });
  } catch (e) {
    if (e?.name === 'AbortError') throw new Error('Stopped.');
    throw new Error('Anthropic could not be reached. Check the internet connection (an ad blocker or firewall may block api.anthropic.com).');
  }
  let data = null;
  try { data = await response.json(); } catch { data = null; }
  if (!response.ok) throw new Error(errorMessage(response.status, data));
  if (data?.stop_reason === 'refusal') throw new Error('The AI declined to answer this question.');
  const text = (Array.isArray(data?.content) ? data.content : []).filter((b) => b?.type === 'text').map((b) => b.text).join('\n').trim();
  if (!text) throw new Error('The AI gave an empty answer. Try again.');
  return { text, truncated: data?.stop_reason === 'max_tokens', usage: data?.usage || null };
}

const errorsIn = (findings) => (findings || []).filter((f) => f.severity === 'error');

// Ask, check the script in the answer with Script Lab, and when it has errors send the findings back.
// ask(messages) -> { text }; check(source) -> findings. Returns the last answer, its script and its findings.
export async function askAndCheck({ ask, check, prompt, task, maxRounds = MAX_ROUNDS, onRound = () => {} }) {
  const messages = [{ role: 'user', content: prompt }];
  let last = { text: '', code: null, findings: [], rounds: 0, passed: false };
  for (let round = 1; round <= maxRounds; round += 1) {
    onRound(round);
    const answer = await ask(messages);
    const code = isCodeTask(task) ? extractCode(answer.text) : null;
    const findings = code !== null ? check(code) : [];
    last = { text: answer.text, code, findings, rounds: round, passed: code !== null && errorsIn(findings).length === 0, truncated: Boolean(answer.truncated) };
    if (!isCodeTask(task) || last.passed) return last;
    messages.push({ role: 'assistant', content: answer.text });
    messages.push({ role: 'user', content: code === null
      ? 'Your answer has no ```lsl code block. Answer again with the whole script in one ```lsl code block.'
      : buildRetry(findings) });
  }
  return last;
}

// How many lines differ between two texts (a short summary for the page, not a full diff).
export function changedLines(before, after) {
  const a = String(before).split('\n');
  const b = String(after).split('\n');
  const n = Math.max(a.length, b.length);
  let changed = 0;
  for (let i = 0; i < n; i += 1) if (a[i] !== b[i]) changed += 1;
  return changed;
}
