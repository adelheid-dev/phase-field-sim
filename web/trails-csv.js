// Parser do trails.csv exportado por pfs::SimulationEngine::writeTrailsCsv (src/sim/SimulationEngine.cpp).
//
// Formato exato gerado pelo C++:
//   particle_id,generation,point,t,x,y,z,density
//   - uma linha por ponto de trilha;
//   - point = 0 e o ponto mais antigo do TrailBuffer, point = n-1 o mais recente;
//   - cada particula aparece com uma unica generation (a trilha e limpa ao reiniciar);
//   - nao ha velocidade nem fase no arquivo: a velocidade e derivada aqui por
//     diferencas finitas entre pontos consecutivos (|dx| / dt).
//
// Modulo ES puro, sem dependencias: roda no navegador e no Node.

export const TRAILS_COLUMNS = Object.freeze([
  'particle_id', 'generation', 'point', 't', 'x', 'y', 'z', 'density',
]);

// Gramatica estrita: Number('') === 0 e Number('0x10') === 16, entao Number() sozinho
// aceitaria campos vazios ou hexadecimais em silencio. O C++ (iostream) so escreve
// inteiros decimais e reais em notacao fixa/cientifica.
const INT_RE = /^\d+$/;
const REAL_RE = /^[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?$/;

function intField(raw, name, line) {
  const v = raw.trim();
  if (!INT_RE.test(v)) throw new TrailsCsvError(`${name} deve ser inteiro nao negativo (recebido "${raw}")`, line);
  const n = Number(v);
  if (!Number.isSafeInteger(n)) throw new TrailsCsvError(`${name} fora do intervalo (recebido "${raw}")`, line);
  return n;
}

function realField(raw, name, line) {
  const v = raw.trim();
  const x = REAL_RE.test(v) ? Number(v) : NaN;
  if (!Number.isFinite(x)) throw new TrailsCsvError(`${name} deve ser um numero real finito (recebido "${raw}")`, line);
  return x;
}

export class TrailsCsvError extends Error {
  constructor(message, line = null) {
    super(line === null ? message : `linha ${line}: ${message}`);
    this.name = 'TrailsCsvError';
    this.line = line;
  }
}

/**
 * @typedef {Object} Trail
 * @property {number} id           particle_id
 * @property {number} generation
 * @property {Float64Array} t      tempos (crescentes)
 * @property {Float32Array} pos    x,y,z intercalados (3 * n)
 * @property {Float32Array} density
 * @property {Float32Array} speed  velocidade por ponto (diferencas finitas; ponto 0 copia o 1)
 */

/**
 * @param {string} text conteudo completo do CSV
 * @returns {{ trails: Trail[], stats: Object }}
 */
export function parseTrailsCsv(text) {
  if (typeof text !== 'string' || text.length === 0) {
    throw new TrailsCsvError('arquivo vazio');
  }
  if (text.charCodeAt(0) === 0xfeff) text = text.slice(1); // BOM

  let lineStart = 0;
  let lineNo = 0;
  const nextLine = () => {
    if (lineStart >= text.length) return null;
    let end = text.indexOf('\n', lineStart);
    if (end === -1) end = text.length;
    let line = text.slice(lineStart, end);
    if (line.endsWith('\r')) line = line.slice(0, -1); // CRLF (Windows)
    lineStart = end + 1;
    lineNo += 1;
    return line;
  };

  const header = nextLine();
  const cols = header.split(',').map((c) => c.trim());
  if (cols.length !== TRAILS_COLUMNS.length || cols.some((c, i) => c !== TRAILS_COLUMNS[i])) {
    throw new TrailsCsvError(
      `cabecalho inesperado "${header}". Esperado "${TRAILS_COLUMNS.join(',')}"`, 1);
  }

  // Acumula por particula (ids sao 0..N-1, mas nao assumimos isso).
  const byId = new Map();
  let rows = 0;
  for (let line = nextLine(); line !== null; line = nextLine()) {
    if (line.length === 0) continue;
    const f = line.split(',');
    if (f.length !== TRAILS_COLUMNS.length) {
      throw new TrailsCsvError(`esperadas ${TRAILS_COLUMNS.length} colunas, encontradas ${f.length}`, lineNo);
    }
    const id = intField(f[0], 'particle_id', lineNo);
    const gen = intField(f[1], 'generation', lineNo);
    const point = intField(f[2], 'point', lineNo);
    const t = realField(f[3], 't', lineNo);
    const x = realField(f[4], 'x', lineNo);
    const y = realField(f[5], 'y', lineNo);
    const z = realField(f[6], 'z', lineNo);
    const dens = realField(f[7], 'density', lineNo);
    if (dens < 0) {
      throw new TrailsCsvError(`density = |Psi|^2 nao pode ser negativa (recebido ${f[7]})`, lineNo);
    }
    let acc = byId.get(id);
    if (!acc) {
      acc = { id, generation: gen, point: [], t: [], x: [], y: [], z: [], d: [] };
      byId.set(id, acc);
    } else if (acc.generation !== gen) {
      throw new TrailsCsvError(`particula ${id} com mais de uma generation (${acc.generation} e ${gen})`, lineNo);
    }
    acc.point.push(point); acc.t.push(t);
    acc.x.push(x); acc.y.push(y); acc.z.push(z); acc.d.push(dens);
    rows += 1;
  }
  if (rows === 0) throw new TrailsCsvError('nenhuma linha de dados');

  const trails = [];
  const tValues = new Set();
  const bbMin = [Infinity, Infinity, Infinity];
  const bbMax = [-Infinity, -Infinity, -Infinity];
  let dMin = Infinity, dMax = -Infinity, vMin = Infinity, vMax = -Infinity;
  let genMin = Infinity, genMax = -Infinity, ptsMin = Infinity, ptsMax = 0;
  const dts = [];

  const ids = [...byId.keys()].sort((a, b) => a - b);
  for (const id of ids) {
    const a = byId.get(id);
    const n = a.point.length;
    // Ordena por 'point' (o C++ ja escreve em ordem; isto so torna o parser robusto).
    const order = Array.from({ length: n }, (_, i) => i).sort((i, j) => a.point[i] - a.point[j]);
    const tr = {
      id, generation: a.generation,
      t: new Float64Array(n), pos: new Float32Array(3 * n),
      density: new Float32Array(n), speed: new Float32Array(n),
    };
    for (let k = 0; k < n; k++) {
      const i = order[k];
      if (a.point[i] !== k) {
        throw new TrailsCsvError(`particula ${id}: indices 'point' nao sao 0..${n - 1} contiguos`);
      }
      tr.t[k] = a.t[i];
      tr.pos[3 * k] = a.x[i]; tr.pos[3 * k + 1] = a.y[i]; tr.pos[3 * k + 2] = a.z[i];
      tr.density[k] = a.d[i];
      if (k > 0 && !(tr.t[k] > tr.t[k - 1])) {
        throw new TrailsCsvError(`particula ${id}: tempo nao crescente no ponto ${k}`);
      }
    }
    for (let k = 0; k < n; k++) {
      tValues.add(tr.t[k].toFixed(9));
      for (let c = 0; c < 3; c++) {
        const v = tr.pos[3 * k + c];
        if (v < bbMin[c]) bbMin[c] = v;
        if (v > bbMax[c]) bbMax[c] = v;
      }
      dMin = Math.min(dMin, tr.density[k]); dMax = Math.max(dMax, tr.density[k]);
      if (k > 0) {
        const dt = tr.t[k] - tr.t[k - 1];
        if (dts.length < 4096) dts.push(dt);
        const dx = tr.pos[3 * k] - tr.pos[3 * k - 3];
        const dy = tr.pos[3 * k + 1] - tr.pos[3 * k - 2];
        const dz = tr.pos[3 * k + 2] - tr.pos[3 * k - 1];
        tr.speed[k] = Math.hypot(dx, dy, dz) / dt;
        vMin = Math.min(vMin, tr.speed[k]); vMax = Math.max(vMax, tr.speed[k]);
      }
    }
    if (n > 1) tr.speed[0] = tr.speed[1];
    genMin = Math.min(genMin, a.generation); genMax = Math.max(genMax, a.generation);
    ptsMin = Math.min(ptsMin, n); ptsMax = Math.max(ptsMax, n);
    trails.push(tr);
  }

  dts.sort((p, q) => p - q);
  const tSorted = [...tValues].map(Number).sort((p, q) => p - q);
  const stats = {
    rows,
    particles: trails.length,
    steps: tSorted.length,                       // instantes distintos gravados
    tMin: tSorted[0],
    tMax: tSorted[tSorted.length - 1],
    dt: dts.length ? dts[dts.length >> 1] : 0,   // mediana do intervalo entre pontos
    pointsPerTrail: { min: ptsMin, max: ptsMax },
    generation: { min: genMin, max: genMax },
    bbox: { min: bbMin, max: bbMax },
    density: { min: dMin, max: dMax },
    speed: { min: Number.isFinite(vMin) ? vMin : 0, max: Number.isFinite(vMax) ? vMax : 0 },
  };
  return { trails, stats };
}

/** Busca binaria: maior indice k com t[k] <= time (ou -1). */
export function indexAtTime(t, time) {
  let lo = 0, hi = t.length - 1, ans = -1;
  while (lo <= hi) {
    const mid = (lo + hi) >> 1;
    if (t[mid] <= time) { ans = mid; lo = mid + 1; } else { hi = mid - 1; }
  }
  return ans;
}
