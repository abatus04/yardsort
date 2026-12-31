// Checks the browser engine in web/yardsort.html against the C++ answers.
const fs = require('fs'), path = require('path'), vm = require('vm');
const root = path.resolve(__dirname, '..');
const html = fs.readFileSync(path.join(root, 'web/yardsort.html'), 'utf8');
const start = html.indexOf('/* ======================== Solver engine');
const end = html.indexOf('/* ======================== Campaign levels');
if (start < 0 || end <= start) throw new Error('engine section not found');
const engine = { performance: require('perf_hooks').performance };
vm.createContext(engine);
vm.runInContext(html.slice(start, end), engine);

const fixtures = JSON.parse(fs.readFileSync(path.join(root, 'tests/parity_fixtures.json'), 'utf8'));
const plain = s => JSON.stringify([s.stacks, s.targetIndex]);
let bad = 0, transitions = 0;
for (const f of fixtures) {
  const bfs = engine.solveBFS(f.state, f.rules, 20000);
  if (engine.h0(f.state, f.rules) !== f.h0 || engine.h1(f.state, f.rules) !== f.h1) bad++;
  if ((bfs.solvable ? bfs.minimumMoves : -1) !== f.distance) bad++;
  const moves = engine.generateLegalMoves(f.state, f.rules);
  if (moves.length !== f.moves.length) bad++;
  moves.forEach((m, i) => {
    const want = f.moves[i];
    if (!want || m.src !== want.src || m.dst !== want.dst || plain(engine.applyMove(f.state, m)) !== plain(want.next)) bad++;
    transitions++;
  });
}
console.log(`${fixtures.length} states, ${transitions} transitions, ${bad} mismatches`);
process.exit(bad ? 1 : 0);
