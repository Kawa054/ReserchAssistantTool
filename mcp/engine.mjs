import createModule from './generated/odsat.mjs';
import presets from './generated/presets.mjs';

export { presets };
const module = await createModule();

export function propagate(system, args) {
  const tube = system === 'maxwell';
  const {steps, includeMesh, ...parameters} = args;
  const faces = steps * (tube ? 12 * (parameters.N ?? 10) : 8);
  check(!includeMesh || faces <= 1024, 'Use at most 1024 triangles for includeMesh or request summary only.');
  const result = tube ? module.maxwell(parameters, steps, includeMesh)
                      : module.spidron(parameters, steps, includeMesh);
  if (!result.points.length) throw new RangeError(result.error);
  if (includeMesh) {
    result.positions = Array.from(result.positions);
    result.indices = Array.from(result.indices);
  }
  return {
    system, steps, ...result,
    stoppedAt: result.error ? result.completed + 1 : null,
    columns: tube ? ['step','meanD','minD','maxD'] : ['theta','I'],
  };
}

function check(ok, message) {
  if (!ok) throw new RangeError(message);
}
function integer(x, min, max) {
  return Number.isInteger(x) && x >= min && x <= max;
}
function checkInitial(d, rho, signed) {
  check(Number.isFinite(d) && Math.abs(d) <= 1e6, 'Invalid d');
  check(Number.isFinite(rho) && Math.abs(rho) <= Math.PI, 'rho must be in [-pi, pi] radians');
  check(signed || d >= 0, 'Negative d is disabled');
}

// One synchronous session. Always dispose the embind handle, even for invalid
// or interrupted experiments. No mutable experiment is shared across calls.
export function simulate(design, allowNegative, run) {
  const { parameters, data } = design;
  const { n, N, s, mu = 0 } = parameters;
  check(integer(n, 1, 64) && integer(N, 3, 512), 'Require n=1..64, N=3..512');
  check(Number.isFinite(s) && s >= 0.01 && s <= 100, 'Require 0.01 <= s <= 100');
  check(Number.isFinite(mu) && Math.abs(mu) <= 1e6, 'Invalid mu');
  check(typeof allowNegative === 'boolean', 'allowNegative must be boolean');
  for (const key of ['k', 'sigma', 'l_L', 'l_M', 'l_R']) {
    const row = data[key];
    check(Array.isArray(row) && row.length === n, key + ' must have length n');
    for (const v of row) {
      const valid = key === 'k' ? v === 0 || v === 1 :
        key === 'sigma' ? v === 'M' || v === 'V' :
        Number.isFinite(v) && v > 0 && v <= 1e6;
      check(valid, 'Invalid ' + key);
    }
  }
  const instance = new module.Simulation({parameters: {n, N, s, mu}, data}, allowNegative);
  try {
    return run({
      trace(d, rho, steps) {
        checkInitial(d, rho, allowNegative);
        check(integer(steps, 1, 10000), 'Require 1..10000 iterations');
        return instance.trace(d, rho, steps);
      },
      surface(d, rho, steps) {
        checkInitial(d, rho, allowNegative);
        check(integer(steps, 0, 128) && steps * n * N <= 60000,
          'Mesh budget exceeded (128 steps, 120000 triangles)');
        return instance.surface(d, rho, steps);
      },
    });
  } finally {
    instance.delete();
  }
}
