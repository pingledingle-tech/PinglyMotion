// Bundles the Script Lab web editor (editor-src.js and CodeMirror 6) into one ES module, docs/scriptlab/editor.js.
// Run after changing editor-src.js or the versions in package.json: npm install && npm run build. The licence
// comments of CodeMirror (MIT) are kept at the end of the file.
import { build } from 'esbuild';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';

const here = dirname(fileURLToPath(import.meta.url));
await build({
  entryPoints: [join(here, 'editor-src.js')],
  outfile: join(here, '../../../../docs/scriptlab/editor.js'),
  bundle: true,
  format: 'esm',
  minify: true,
  legalComments: 'eof',
  target: ['es2020'],
  banner: { js: '// Script Lab web editor (WP-15), built by tools/web/scriptlab/editor/build.mjs from editor-src.js. CodeMirror 6: MIT licence, (c) Marijn Haverbeke and others. Do not edit by hand.' },
});
console.log('wrote docs/scriptlab/editor.js');
