// A stand-in for the Script Lab program (pinglyscript.js and .wasm) in the figure page test (WP-28,
// tools/web/scriptlab/figure_test.mjs), so the figure can be tested without a WebAssembly build. It answers the
// requests the page makes; "run" logs one animation_start or animation_stop line per llStartAnimation or
// llStopAnimation call in the script, and one object_animation line per llStartObjectAnimation or llStopObjectAnimation
// call (an Animesh object, WP-32), in the order they are written, one simulated second apart from 1 s.
// Never published: the real program is built by .github/workflows/scriptlab-web.yml.
window.createPinglyScript = async function createPinglyScript() {
  function answer(request) {
    switch (request.op) {
      case 'names': return { ok: true, names: {} };
      case 'examples': return { ok: true, examples: [] };
      case 'version': return { ok: true, result: { version: 'stand-in' } };
      case 'check':
      case 'rlv': return { ok: true, result: { passed: true, findings: [] } };
      case 'run': {
        const log = [{ t: 0, type: 'state', name: 'default' }];
        const re = /ll(Start|Stop)(Object)?Animation\s*\(\s*"([^"]*)"\s*\)/g;
        let m, t = 1;
        while ((m = re.exec(request.source))) {
          if (m[2]) log.push({ t, type: 'object_animation', op: m[1] === 'Start' ? 'start' : 'stop', animation: m[3] });
          else log.push({ t, type: m[1] === 'Start' ? 'animation_start' : 'animation_stop', name: m[3] });
          t += 1;
        }
        return { ok: true, result: { passed: true, findings: [], answer: { log, time: request.seconds || 10 } } };
      }
      default: return { ok: false, error: 'not in the stand-in' };
    }
  }
  return { ccall: (_name, _ret, _types, args) => JSON.stringify(answer(JSON.parse(args[0]))) };
};
