// Verifica que um CSV gerado pelo simulador C++ e aceito pelo parser do
// visualizador web (web/trails-csv.js). Usado pela CI para impedir que o
// formato do C++ e o do frontend saiam de sincronia.
//
//   node tests/web/check_trails_csv.mjs trails.csv [particulasEsperadas]
import { readFileSync } from 'node:fs';
import { parseTrailsCsv } from '../../web/trails-csv.js';

const [, , path, expectedParticles] = process.argv;
if (!path) {
  console.error('uso: node tests/web/check_trails_csv.mjs <trails.csv> [particulas]');
  process.exit(2);
}

try {
  const { trails, stats } = parseTrailsCsv(readFileSync(path, 'utf8'));
  if (trails.length === 0) throw new Error('nenhuma trilha');
  if (expectedParticles !== undefined && stats.particles !== Number(expectedParticles)) {
    throw new Error(`esperadas ${expectedParticles} particulas, encontradas ${stats.particles}`);
  }
  if (!(stats.dt > 0) || !(stats.tMax >= stats.tMin)) throw new Error('tempos inconsistentes');
  console.log(`ok: ${stats.particles} particulas, ${stats.rows} pontos, ${stats.steps} passos, ` +
              `t=[${stats.tMin}, ${stats.tMax}], dt=${stats.dt.toFixed(4)}`);
} catch (err) {
  console.error(`FALHA: ${path}: ${err.message}`);
  process.exit(1);
}
