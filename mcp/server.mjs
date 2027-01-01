#!/usr/bin/env node
// Local, stateless MCP server. No file path arguments or network transport.
import { McpServer } from '@modelcontextprotocol/server';
import { StdioServerTransport } from '@modelcontextprotocol/server/stdio';
import { z } from 'zod';
import { presets, simulate, propagate } from './engine.mjs';

const server = new McpServer({ name: 'odsat', version: '0.1.0' });
const integer = (min, max) => z.number().int().min(min).max(max);
const N = integer(3, 512);
const length = z.array(z.number().positive().max(1e6)).min(1).max(64);
const scale = z.number().min(0.01).max(100);
const drift = z.number().min(-1e6).max(1e6);
const design = z.object({
  parameters: z.strictObject({ n: integer(1, 64), N, s: scale, mu: drift.optional() }),
  data: z.strictObject({
    k: z.array(integer(0, 1)).min(1).max(64),
    sigma: z.array(z.enum(['M', 'V'])).min(1).max(64),
    l_L: length, l_M: length, l_R: length,
  }),
});
const initial = z.strictObject({
  d: z.number().min(-1e6).max(1e6),
  rho: z.number().min(-Math.PI).max(Math.PI).describe('Angle in radians'),
});
const common = {
  preset: z.enum(Object.keys(presets)).optional().describe('Default coupled. Omit for custom design.'),
  design: design.optional().describe('Inline desktop JSON. Supply initial too. Missing mu defaults to 0.'),
  initial: initial.optional(),
  allowNegative: z.boolean().optional().describe('Default is the preset setting, or false for custom data.'),
  parameters: z.strictObject({ N: N.optional(), s: scale.optional(), mu: drift.optional() }).optional()
    .describe('Overrides applied to the base parameters'),
};

function resolve(args) {
  if (args.design && (args.preset || !args.initial)) {
    throw new Error('With design, specify initial and omit preset.');
  }
  const source = args.design ?? presets[args.preset ?? 'coupled'];
  return {
    parameters: { mu: 0, ...source.parameters, ...args.parameters },
    data: source.data,
    initial: args.initial ?? source.initial,
    allowNegative: args.allowNegative ?? source.allowNegative ?? false,
  };
}

function tool(name, description, schema, compute) {
  server.registerTool(name, {
    description, inputSchema: z.strictObject(schema),
    annotations: { readOnlyHint: true, destructiveHint: false, idempotentHint: true, openWorldHint: false },
  }, args => {
    try {
      const result = compute(args);
      return { content: [{ type: 'text', text: JSON.stringify(result) }], structuredContent: result };
    } catch (err) {
      return { isError: true, content: [{ type: 'text', text: err.message }] };
    }
  });
}

tool('list_presets', 'List annular origami presets. Maxwell and Spidron have their own simulation tools.',
  {}, () => ({ presets }));

const angle = z.number().min(-Math.PI).max(Math.PI);
tool('simulate_maxwell', 'Propagate a Maxwell tube for complete six-stage rings. Returns mean, minimum and maximum A half-chords by step. The input uses a second harmonic perturbation around a circle. Angles in radians except alphaDeg. Optional indexed mesh up to 1024 triangles.',
  {
    N: integer(3,128).optional(),
    alphaDeg: z.number().gt(0).lt(90).optional(),
    radius: z.number().positive().max(100).optional(),
    tilt: angle.optional(), tiltWave: angle.optional(),
    radialWave: z.number().gt(-1).lt(1).optional(),
    heightWave: z.number().min(-10).max(10).optional(),
    offsets: z.array(z.tuple([z.number(),z.number()])).min(3).max(128).optional()
      .describe('One [dx,dy] displacement of the flat B joint per cell. Length must equal N.'),
    steps: integer(1,128).default(3), includeMesh: z.boolean().default(false),
  }, args => propagate('maxwell', args));

tool('simulate_spidron', 'Propagate a quadrilateral Spidron on a local C2 branch. Each point is the signed diagonal angle theta (rad) and half-diagonal I divided by the current side. Use s*(cos(rotation)+sin(rotation)) < 1. Optional indexed mesh.',
  {
    s: z.number().gt(0).lt(1).optional(),
    rotation: z.number().gt(0).lt(Math.PI/2).optional(),
    theta: z.number().gt(-Math.PI).lt(Math.PI).optional(),
    I: z.number().gt(0).lt(1).optional(),
    steps: integer(1,128).default(6), includeMesh: z.boolean().default(false),
  }, args => propagate('spidron', args));

function traceStats(x, steps, orbit) {
  let min = Math.fround(x.initial.d), max = min;
  for (const value of orbit.d) {
    min = Math.min(min, value);
    max = Math.max(max, value);
  }
  const completed = orbit.d.length;
  return {
    completed, stoppedAt: completed < steps ? completed + 1 : null, minD: min, maxD: max,
    final: { d: orbit.d.at(-1) ?? Math.fround(x.initial.d), rho: orbit.rho.at(-1) ?? Math.fround(x.initial.rho) },
  };
}

tool('compute_orbit', 'Compute an orbit, keeping the finite prefix. Point 0 is the input. stoppedAt is the first rejected step (domain or negative-value rule).',
  { ...common, steps: integer(1, 10000).default(100), summaryOnly: z.boolean().default(false) },
  args => {
    const x = resolve(args);
    const { d, rho } = x.initial;
    return simulate(x, x.allowNegative, sim => {
      const orbit = sim.trace(d, rho, args.steps);
      const result = { experiment: x, steps: args.steps, ...traceStats(x, args.steps, orbit) };
      if (!args.summaryOnly) {
        if (args.steps > 512) throw new Error('Use summaryOnly for more than 512 steps.');
        result.columns = ['d', 'rho'];
        result.points = [[Math.fround(d), Math.fround(rho)],
          ...Array.from(orbit.d, (v, i) => [v, orbit.rho[i]])];
      }
      return result;
    });
  });

tool('sweep_N', 'Compare up to 128 values of N using the same initial state and design. Reports finite prefix and range, not a chaos classification.',
  { ...common, values: z.array(N).min(1).max(128), steps: integer(1, 10000).default(100) },
  args => {
    const base = resolve(args);
    if (args.steps * args.values.length * base.parameters.n > 3000000) {
      throw new Error('Too many ring updates. Reduce steps or batch size.');
    }
    const rows = args.values.map(value => {
      const x = { ...base, parameters: { ...base.parameters, N: value } };
      const orbit = simulate(x, x.allowNegative, sim => sim.trace(x.initial.d, x.initial.rho, args.steps));
      return { N: value, ...traceStats(x, args.steps, orbit) };
    });
    return { base, steps: args.steps, rows };
  });

tool('generate_surface', 'Generate the desktop triangulated surface up to the last valid orbit step. May stop earlier, e.g. at d=0. Optional flat xyz and zero-based triangle arrays for small meshes.',
  { ...common, steps: integer(1, 128).default(12), includeMesh: z.boolean().default(false) },
  args => {
    const x = resolve(args);
    const { d, rho } = x.initial;
    if (args.includeMesh && args.steps * x.parameters.n * x.parameters.N > 512) {
      throw new Error('Use at most 1024 triangles for includeMesh or request summary only.');
    }
    return simulate(x, x.allowNegative, sim => {
      const orbit = sim.trace(d, rho, args.steps);
      const mesh = sim.surface(d, rho, orbit.d.length);
      const result = {
        experiment: x, steps: args.steps, orbitSteps: orbit.d.length, surfaceSteps: mesh.steps,
        stoppedBy: mesh.steps < orbit.d.length ? 'geometry' : mesh.steps < args.steps ? 'orbit' : null,
        vertices: mesh.positions.length / 3, triangles: mesh.indices.length / 3,
      };
      if (mesh.positions.length) {
        const min = [Infinity, Infinity, Infinity], max = min.map(v => -v);
        mesh.positions.forEach((v, i) => {
          min[i % 3] = Math.min(min[i % 3], v);
          max[i % 3] = Math.max(max[i % 3], v);
        });
        result.bounds = { min, max };
      }
      if (args.includeMesh) {
        result.positions = Array.from(mesh.positions);
        result.indices = Array.from(mesh.indices);
      }
      return result;
    });
  });

await server.connect(new StdioServerTransport());
