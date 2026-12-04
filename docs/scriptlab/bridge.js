// Script Lab on the web (WP-15): loads the Script Lab program (pinglyscript.js and .wasm, built from
// the same code as PinglyMotion's Script Lab and the pinglyscript tool) and asks it questions.
// Everything runs in this browser; nothing is sent anywhere. Requests: src/scriptweb/scriptwebapi.h.
//
//   const lab = await loadPinglyScript('.');
//   lab.ask({ op: 'check', name: 'door.lsl', source: '...' })  ->  { ok, exit, result }

function loadScript(src) {
  return new Promise((resolve, reject) => {
    const tag = document.createElement('script');
    tag.src = src;
    tag.onload = resolve;
    tag.onerror = () => reject(new Error(`${src} could not be loaded`));
    document.head.append(tag);
  });
}

export async function loadPinglyScript(base = '.') {
  if (typeof window.createPinglyScript !== 'function') await loadScript(`${base}/pinglyscript.js`);
  const lines = [];
  const program = await window.createPinglyScript({
    locateFile: (file) => `${base}/${file}`,
    // what the program prints is kept here, not in the console
    print: (text) => lines.push(text),
    printErr: (text) => lines.push(text),
  });
  return {
    ask(request) {
      const answer = program.ccall('pinglyscript_call', 'string', ['string'], [JSON.stringify(request)]);
      return JSON.parse(answer);
    },
    printed: lines,
  };
}
