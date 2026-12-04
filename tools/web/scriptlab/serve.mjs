// A small local web server for the Script Lab web page tests (WP-15). Serves files from several
// folders under URL prefixes, only files below those folders, with the right type for .wasm.
import { createServer } from 'node:http';
import { readFile } from 'node:fs/promises';
import { extname, join, normalize, resolve, sep } from 'node:path';

const types = {
  '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.mjs': 'text/javascript; charset=utf-8',
  '.css': 'text/css; charset=utf-8', '.json': 'application/json', '.wasm': 'application/wasm',
  '.data': 'application/octet-stream', '.svg': 'image/svg+xml', '.lsl': 'text/plain; charset=utf-8',
};

// mounts: { '/': '/path/to/folder', '/extra/': '/other/folder' }, or a list of [prefix, folder] pairs when one prefix
// has several folders (the first that holds the file wins); pages: { '/harness.html': '<html>...' }
export async function serve(mounts, pages = {}) {
  const roots = (Array.isArray(mounts) ? mounts : Object.entries(mounts)).map(([prefix, dir]) => [prefix, resolve(dir)])
    .sort((a, b) => b[0].length - a[0].length); // stable: same-prefix folders keep their order
  const server = createServer(async (req, res) => {
    const path = decodeURIComponent(new URL(req.url, 'http://x').pathname);
    if (pages[path] !== undefined) {
      res.writeHead(200, { 'Content-Type': types['.html'] });
      res.end(pages[path]);
      return;
    }
    for (const [prefix, base] of roots) {
      if (!path.startsWith(prefix)) continue;
      const file = normalize(join(base, path.slice(prefix.length) || 'index.html'));
      if (file !== base && !file.startsWith(base + sep)) continue;
      try {
        const body = await readFile(file.endsWith(sep) ? join(file, 'index.html') : file);
        res.writeHead(200, { 'Content-Type': types[extname(file)] || 'application/octet-stream' });
        res.end(body);
        return;
      } catch {
        // try the next mount
      }
    }
    res.writeHead(404);
    res.end();
  });
  await new Promise((ok) => server.listen(0, '127.0.0.1', ok));
  return { server, url: `http://127.0.0.1:${server.address().port}` };
}
