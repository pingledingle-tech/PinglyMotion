// The editor of the Script Lab web page (WP-15): CodeMirror 6 with LSL colours, the program's own suggestions,
// help on hover and the check's findings marked in the text. Bundled into docs/scriptlab/editor.js by build.mjs
// (npm install && npm run build in this folder). All answers come from the Script Lab program (bridge.js),
// so the editor knows nothing of LSL by itself.
import { EditorState, Compartment } from '@codemirror/state';
import {
  EditorView, keymap, lineNumbers, highlightActiveLine, highlightActiveLineGutter, drawSelection, hoverTooltip,
} from '@codemirror/view';
import { defaultKeymap, history, historyKeymap, indentWithTab } from '@codemirror/commands';
import { StreamLanguage, HighlightStyle, syntaxHighlighting, indentOnInput, bracketMatching, indentUnit } from '@codemirror/language';
import { autocompletion, closeBrackets, closeBracketsKeymap, completionKeymap, startCompletion } from '@codemirror/autocomplete';
import { linter, lintGutter, setDiagnostics, forceLinting } from '@codemirror/lint';
import { search, searchKeymap } from '@codemirror/search';
import { tags } from '@lezer/highlight';

const KEYWORDS = new Set(['default', 'state', 'if', 'else', 'for', 'do', 'while', 'jump', 'return', 'print']);
const TYPES = new Set(['integer', 'float', 'string', 'key', 'vector', 'rotation', 'quaternion', 'list']);

// the LSL colours: words come from the program's own lists (names), so a new function is coloured without a change here
function lslLanguage(names) {
  const functions = new Set(names.function || []);
  const events = new Set(names.event || []);
  const constants = new Set(names.constant || []);
  return StreamLanguage.define({
    name: 'lsl',
    startState: () => ({ inComment: false }),
    token(stream, st) {
      if (st.inComment) {
        if (stream.skipTo('*/')) { stream.match('*/'); st.inComment = false; } else stream.skipToEnd();
        return 'comment';
      }
      if (stream.eatSpace()) return null;
      if (stream.match('//')) { stream.skipToEnd(); return 'comment'; }
      if (stream.match('/*')) { st.inComment = true; return 'comment'; }
      if (stream.peek() === '"') {
        stream.next();
        let escaped = false;
        let ch;
        while ((ch = stream.next()) != null) {
          if (ch === '"' && !escaped) break;
          escaped = !escaped && ch === '\\';
        }
        return 'string';
      }
      if (stream.match(/^0x[0-9a-fA-F]+/) || stream.match(/^(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?f?/)) return 'number';
      if (stream.match(/^[A-Za-z_][A-Za-z0-9_]*/)) {
        const word = stream.current();
        if (KEYWORDS.has(word)) return 'keyword';
        if (TYPES.has(word)) return 'typeName';
        if (functions.has(word)) return 'lslFunction';
        if (events.has(word)) return 'lslEvent';
        if (constants.has(word) || word === 'TRUE' || word === 'FALSE') return 'lslConstant';
        return 'variableName';
      }
      stream.next();
      return null;
    },
    languageData: { commentTokens: { line: '//', block: { open: '/*', close: '*/' } } },
    tokenTable: {
      lslFunction: tags.function(tags.variableName),
      lslEvent: tags.labelName,
      lslConstant: tags.constant(tags.name),
    },
  });
}

// colours as CSS classes; scriptlab.css gives them colours from the site's tokens (light and dark)
const lslHighlight = HighlightStyle.define([
  { tag: tags.keyword, class: 'tok-keyword' },
  { tag: tags.typeName, class: 'tok-type' },
  { tag: tags.string, class: 'tok-string' },
  { tag: tags.comment, class: 'tok-comment' },
  { tag: tags.number, class: 'tok-number' },
  { tag: tags.function(tags.variableName), class: 'tok-function' },
  { tag: tags.labelName, class: 'tok-event' },
  { tag: tags.constant(tags.name), class: 'tok-constant' },
]);

const KIND_TYPE = { Function: 'function', Event: 'method', Constant: 'constant', Type: 'type', Keyword: 'keyword', 'Script name': 'variable', Command: 'property' };

// the program's suggestion engine as a completion source
function completionSource(ask, mode) {
  return (context) => {
    const source = context.state.doc.toString();
    const answer = ask({ op: 'suggest', source, cursor: context.pos, requested: context.explicit, mode: mode() });
    if (!answer.ok || !answer.items.length) return null;
    const options = answer.items.slice(0, 200).map((item) => ({
      label: item.name,
      type: KIND_TYPE[item.kind] || 'text',
      detail: item.mark ? `${item.kind} · ${item.mark}` : item.kind,
      info: () => {
        const box = document.createElement('div');
        box.className = 'cm-help';
        const plain = document.createElement('p');
        plain.textContent = item.plain || '';
        box.append(plain);
        if (item.detail && item.detail !== item.kind) {
          const detail = document.createElement('p');
          detail.className = 'cm-help-detail';
          detail.textContent = item.detail;
          box.append(detail);
        }
        if (item.example) {
          const example = document.createElement('code');
          example.textContent = item.example;
          box.append(example);
        }
        return box;
      },
      apply: (view, completion, from, to) => {
        const start = item.replaceFrom !== undefined ? item.replaceFrom : from;
        let insert = item.insert;
        let back = item.cursorBack || 0;
        // a function: leave out "()" when a "(" already follows
        if (item.callable && view.state.sliceDoc(to, to + 1) === '(' && insert.endsWith('()')) { insert = insert.slice(0, -2); back = 0; }
        view.dispatch({ changes: { from: start, to, insert }, selection: { anchor: start + insert.length - back } });
      },
    }));
    return { from: answer.from, options, filter: false };
  };
}

function wordAt(state, pos) {
  const line = state.doc.lineAt(pos);
  const text = line.text;
  let start = pos - line.from;
  let end = start;
  while (start > 0 && /\w/.test(text[start - 1])) start -= 1;
  while (end < text.length && /\w/.test(text[end])) end += 1;
  if (start === end) return null;
  return { from: line.from + start, to: line.from + end, text: text.slice(start, end) };
}

// a finding of the check ({line, column, severity, code, message}) as a CodeMirror diagnostic
export function toDiagnostic(doc, finding) {
  const lineNo = Math.min(Math.max(finding.line || 1, 1), doc.lines);
  const line = doc.line(lineNo);
  const from = Math.min(line.from + Math.max((finding.column || 1) - 1, 0), line.to);
  const word = /\w/.test(doc.sliceString(from, from + 1)) ? wordAt({ doc }, from + 1) : null;
  return {
    from,
    to: word && word.from === from ? word.to : Math.min(from + 1, line.to),
    severity: finding.severity === 'error' ? 'error' : 'warning',
    source: finding.code,
    message: finding.message,
  };
}

// parent: the element; doc: the start text; ask: bridge's ask; names: the "names" answer; check(text) returns the
// findings to mark; onChange(text) after every change; mode() the RLV dialect for the suggestions
export function createEditor({ parent, doc = '', ask, names, check, onChange = () => {}, mode = () => 'rlva', label = 'LSL script' }) {
  const readOnly = new Compartment();
  const view = new EditorView({
    parent,
    state: EditorState.create({
      doc,
      extensions: [
        lineNumbers(),
        highlightActiveLineGutter(),
        highlightActiveLine(),
        drawSelection(),
        history(),
        indentUnit.of('    '),
        indentOnInput(),
        bracketMatching(),
        closeBrackets(),
        search({ top: true }),
        lslLanguage(names),
        syntaxHighlighting(lslHighlight),
        autocompletion({ override: [completionSource(ask, mode)], activateOnTyping: true, defaultKeymap: true }),
        linter((v) => check(v.state.doc.toString()).map((f) => toDiagnostic(v.state.doc, f)), { delay: 700 }),
        lintGutter(),
        hoverTooltip((v, pos) => {
          const word = wordAt(v.state, pos);
          if (!word) return null;
          const help = ask({ op: 'help', name: word.text });
          if (!help.ok || !help.found) return null;
          return {
            pos: word.from,
            end: word.to,
            above: true,
            create() {
              const dom = document.createElement('div');
              dom.className = 'cm-help';
              const title = document.createElement('strong');
              title.textContent = `${help.name} (${help.kind})`;
              const plain = document.createElement('p');
              plain.textContent = help.plain;
              dom.append(title, plain);
              if (help.detail && help.detail !== help.kind) {
                const detail = document.createElement('p');
                detail.className = 'cm-help-detail';
                detail.textContent = help.detail;
                dom.append(detail);
              }
              return { dom };
            },
          };
        }),
        keymap.of([...closeBracketsKeymap, ...defaultKeymap, ...searchKeymap, ...historyKeymap, ...completionKeymap, indentWithTab]),
        EditorView.contentAttributes.of({ 'aria-label': label, 'aria-multiline': 'true' }),
        EditorView.updateListener.of((u) => { if (u.docChanged) onChange(u.state.doc.toString()); }),
        readOnly.of(EditorState.readOnly.of(false)),
      ],
    }),
  });
  return {
    view,
    getText: () => view.state.doc.toString(),
    setText(text) { view.dispatch({ changes: { from: 0, to: view.state.doc.length, insert: text }, selection: { anchor: 0 } }); },
    goTo(line, column = 1) {
      const l = view.state.doc.line(Math.min(Math.max(line, 1), view.state.doc.lines));
      const pos = Math.min(l.from + Math.max(column - 1, 0), l.to);
      view.dispatch({ selection: { anchor: pos }, scrollIntoView: true });
      view.focus();
    },
    showFindings(findings) { view.dispatch(setDiagnostics(view.state, findings.map((f) => toDiagnostic(view.state.doc, f)))); },
    relint() { forceLinting(view); },
    suggest() { startCompletion(view); },
    focus() { view.focus(); },
  };
}
