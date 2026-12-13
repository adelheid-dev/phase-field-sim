// Testes unitarios do parser do visualizador (web/trails-csv.js), com o
// executor nativo do Node (node:test, Node >= 18). Rodados pelo CTest:
//   node --test tests/web/trails_csv.test.mjs
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { parseTrailsCsv, indexAtTime, TRAILS_COLUMNS, TrailsCsvError } from '../../web/trails-csv.js';

const HEADER = 'particle_id,generation,point,t,x,y,z,density';
const csv = (...rows) => [HEADER, ...rows].join('\n') + '\n';
const rejects = (text, pattern) => assert.throws(() => parseTrailsCsv(text), (err) => {
  assert.ok(err instanceof TrailsCsvError, `esperado TrailsCsvError, veio ${err}`);
  if (pattern) assert.match(err.message, pattern);
  return true;
});

test('cabecalho exportado pelo C++ (SimulationEngine::writeTrailsCsv)', () => {
  assert.equal(TRAILS_COLUMNS.join(','), HEADER);
});

test('arquivo valido: trilhas, ordem por point e estatisticas', () => {
  const { trails, stats } = parseTrailsCsv(csv(
    '1,2,1,0.5,3,4,0,0.25',      // fora de ordem de proposito
    '1,2,0,0,0,0,0,0.5',
    '0,1,0,0.5,1,0,0,1',
  ));
  assert.equal(trails.length, 2);
  assert.deepEqual(trails.map((t) => t.id), [0, 1]);
  const t1 = trails[1];
  assert.deepEqual([...t1.t], [0, 0.5]);
  assert.deepEqual([...t1.pos], [0, 0, 0, 3, 4, 0]);
  // velocidade por diferencas finitas: |(3,4,0)| / 0.5 = 10; o ponto 0 copia o 1
  assert.equal(t1.speed[1], 10);
  assert.equal(t1.speed[0], 10);
  assert.equal(stats.rows, 3);
  assert.equal(stats.particles, 2);
  assert.equal(stats.steps, 2);
  assert.equal(stats.tMin, 0);
  assert.equal(stats.tMax, 0.5);
  assert.equal(stats.dt, 0.5);
  assert.deepEqual(stats.generation, { min: 1, max: 2 });
  assert.deepEqual(stats.pointsPerTrail, { min: 1, max: 2 });
  assert.deepEqual(stats.bbox.min, [0, 0, 0]);
  assert.deepEqual(stats.bbox.max, [3, 4, 0]);
  assert.equal(stats.density.min, 0.25);
  assert.equal(stats.density.max, 1);
});

test('aceita CRLF (Windows), BOM, linha em branco final e notacao cientifica', () => {
  const text = '﻿' + csv('0,1,0,0,1e-3,-2.5E+1,.5,0', '0,1,1,0.01,5.,0,0,1e-310').replace(/\n/g, '\r\n') + '\r\n';
  const { trails } = parseTrailsCsv(text);
  assert.equal(trails[0].t.length, 2);
  assert.ok(Math.abs(trails[0].pos[0] - 1e-3) < 1e-9);
  assert.equal(trails[0].pos[1], -25);
});

test('rejeita arquivo vazio ou so com cabecalho', () => {
  rejects('', /vazio/);
  rejects(HEADER + '\n', /nenhuma linha/);
});

test('rejeita cabecalho diferente (nomes, ordem ou quantidade)', () => {
  rejects('particle_id,generation,point,t,x,y,z\n0,1,0,0,0,0,0\n', /cabecalho/);
  rejects('particle_id,generation,point,t,y,x,z,density\n0,1,0,0,0,0,0,0\n', /cabecalho/);
  rejects('id,gen,point,t,x,y,z,density\n', /cabecalho/);
});

test('rejeita numero errado de colunas', () => {
  rejects(csv('0,1,0,0,0,0,0'), /colunas/);
  rejects(csv('0,1,0,0,0,0,0,0,9'), /colunas/);
});

test('rejeita campos vazios, hexadecimais, NaN e infinitos', () => {
  rejects(csv('0,1,0,0,,0,0,0.5'), /x deve ser/);
  rejects(csv('0,1,0,0,0x10,0,0,0.5'), /x deve ser/);
  rejects(csv('0,1,0,NaN,0,0,0,0.5'), /t deve ser/);
  rejects(csv('0,1,0,0,Infinity,0,0,0.5'), /x deve ser/);
  rejects(csv('0,1,0,0,0,0,inf,0.5'), /z deve ser/);
  rejects(csv('0,1,0,0,0,0,0,1e999'), /density deve ser/);
});

test('rejeita inteiros invalidos em particle_id, generation e point', () => {
  rejects(csv('-1,1,0,0,0,0,0,0.5'), /particle_id/);
  rejects(csv('0,1.5,0,0,0,0,0,0.5'), /generation/);
  rejects(csv('0,1,,0,0,0,0,0.5'), /point/);
});

test('rejeita densidade negativa (|Psi|^2 >= 0)', () => {
  rejects(csv('0,1,0,0,0,0,0,-0.1'), /negativa/);
});

test('rejeita trilha inconsistente', () => {
  rejects(csv('0,1,0,0,0,0,0,1', '0,1,2,0.1,0,0,0,1'), /contiguos/);        // lacuna em point
  rejects(csv('0,1,0,0,0,0,0,1', '0,1,0,0.1,0,0,0,1'), /contiguos/);        // point duplicado
  rejects(csv('0,1,0,0.2,0,0,0,1', '0,1,1,0.1,0,0,0,1'), /tempo nao crescente/);
  rejects(csv('0,1,0,0.2,0,0,0,1', '0,1,1,0.2,0,0,0,1'), /tempo nao crescente/);
  rejects(csv('0,1,0,0,0,0,0,1', '0,2,1,0.1,0,0,0,1'), /generation/);
});

test('indexAtTime: maior k com t[k] <= tempo', () => {
  const t = Float64Array.from([0, 0.1, 0.2, 0.3]);
  assert.equal(indexAtTime(t, -1), -1);
  assert.equal(indexAtTime(t, 0), 0);
  assert.equal(indexAtTime(t, 0.15), 1);
  assert.equal(indexAtTime(t, 0.3), 3);
  assert.equal(indexAtTime(t, 9), 3);
});
