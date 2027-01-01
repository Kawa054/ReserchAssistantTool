import assert from 'node:assert/strict';
import { test, after } from 'node:test';
import { fileURLToPath } from 'node:url';
import { Client } from '@modelcontextprotocol/client';
import { StdioClientTransport } from '@modelcontextprotocol/client/stdio';

const client = new Client({name:'odsat-test',version:'1.0.0'});
await client.connect(new StdioClientTransport({
  command:process.execPath, args:[fileURLToPath(new URL('../mcp/server.mjs',import.meta.url))],
}));
after(() => client.close());
const call = (name, args) => client.callTool({name, arguments:args});
async function run(name, args) {
  const response = await call(name,args);
  assert.ok(!response.isError, response.content[0].text);
  return response.structuredContent;
}

test('stdio advertises only local simulation tools', async () => {
  const result = await client.listTools();
  assert.deepEqual(result.tools.map(t=>t.name).sort(), ['compute_orbit','generate_surface','list_presets','simulate_maxwell','simulate_spidron','sweep_N']);
  assert.ok(result.tools.every(t=>t.annotations.readOnlyHint && !t.annotations.openWorldHint));
});
const close = (x,y) => assert.ok(Math.abs(x-y) < 1e-10, `${x} != ${y}`);
function distance(mesh,i,j) {
  return Math.hypot(...[0,1,2].map(k=>mesh.positions[3*i+k]-mesh.positions[3*j+k]));
}
test('asymmetric annular mesh uses R,M,L at U1,U2,U3, and g keeps the endpoints',async()=>{
  const {presets:{asymmetric}} = await run('list_presets',{});
  const {parameters,data}=asymmetric;
  const initial={d:.45,rho:-1.5}; // regular first ring for both connectivities
  for(const k of [0,1]) {
    data.k[0]=k;
    const m=await run('generate_surface',{design:{parameters,data},initial,steps:1,includeMesh:true});
    assert.equal(m.surfaceSteps,1);
    const off=6*parameters.N;
    const [a,b,p,,c]=m.indices.slice(off,off+6);
    assert.deepEqual([a,b,c], k ? [0,24,2] : [24,2,25]);
    for(const [v,l] of [[a,data.l_R[1]],[b,data.l_M[1]],[c,data.l_L[1]]])
      assert.ok(Math.abs(distance(m,v,p)-l)<1e-6);
  }
});
test('Unequal Maxwell rim lengths are preserved in every completed ring',async()=>{
  const offsets=Array.from({length:10},(_,j)=>[0,j===0?.01:0]);
  const m=await run('simulate_maxwell',{offsets,steps:4,includeMesh:true});
  assert.equal(m.completed,3);
  assert.deepEqual(m.parameters.offsets,offsets);
  const w=Math.SQRT1_2,x=w-Math.SQRT2/(1+1/Math.tan(38*Math.PI/180));
  for(let t=0;t<=3;t++) {
    const a=t===0?0:60*t+10, b=t===0?1:60*t;
    close(distance(m,a,b),Math.hypot(x,w+.01));
    close(distance(m,t===0?2:a+1,b),Math.hypot(x,w-.01));
  }
  assert.ok((await call('simulate_maxwell',{offsets:offsets.slice(1)})).isError);
});
test('Maxwell returns only complete rings, matching the three-ring reference', async () => {
  const m = await run('simulate_maxwell',{steps:4,includeMesh:true});
  assert.equal(m.stoppedAt,4);
  assert.equal(m.completed,3);
  assert.equal(m.triangles,360);
  assert.equal(m.vertices,200);
  assert.equal(m.points.length,4);
  assert.equal(m.indices.length,1080);
  assert.equal(m.positions.length,600);
  [1.7827652820544733,-0.0145969204933358,5.6045823492170355].forEach((x,i)=>close(m.positions[570+i],x));
  const alpha = 38*Math.PI/180;
  const a = 1/(Math.cos(alpha)+Math.sin(alpha)), b = Math.SQRT2*a*Math.sin(alpha);
  for (let i=0;i<m.indices.length;i+=6) {
    const [x,y,w,,z] = m.indices.slice(i,i+6);
    const k = Math.floor(i/60)%3;
    close(distance(m,w,x),k===2?a:1);
    close(distance(m,w,z),k===2?a:1);
    close(distance(m,w,y),k===1?Math.SQRT2:b);
  }
  assert.ok(m.points[3][3]-m.points[3][2] > 0.2);
  const symmetric = await run('simulate_maxwell',{tiltWave:0});
  for (const [,mean,min,max] of symmetric.points) { close(min,mean); close(max,mean); }
});
test('Spidron reproduces the six-ring reference, with normalized phase coordinates', async () => {
  const m = await run('simulate_spidron',{includeMesh:true});
  assert.equal(m.stoppedAt,null);
  assert.equal(m.vertices,28);
  assert.equal(m.triangles,48);
  const {s,rotation} = m.parameters;
  const [r1,r2] = [Math.cos(rotation),Math.sin(rotation)].map(v=>Math.sqrt((1+s*s)/2-s*v));
  for (let t=0;t<=6;t++) {
    const side = s**t;
    close(m.points[t][1],distance(m,4*t,4*t+2)/(2*side));
    for(let i=0;i<4;i++) {
      const a=4*t+i, b=4*t+(i+1)%4;
      close(distance(m,a,b),side);
      if (t<6) {
        close(distance(m,a,a+4),side*r1);
        close(distance(m,b,a+4),side*r2);
      }
    }
  }
  close(m.points[6][0],-0.3846789579072378);
  [-0.057472939408677495,0.07886994538794996,0.00950257678503417].forEach((x,i)=>close(m.positions[72+i],x));
  const other = await run('simulate_spidron',{s:0.5,rotation:Math.PI/10,theta:-1.3165788678328,I:0.68,steps:1});
  close(other.points[1][0],-1.44904708688017);
});
test('invalid boundary data and mesh limits return controlled failures',async()=>{
  for (const [tool,args] of [['simulate_maxwell',{N:2}],['simulate_maxwell',{radius:10}],
      ['simulate_maxwell',{includeMesh:true,steps:20}],['simulate_spidron',{s:.99}],['simulate_spidron',{I:1}]]) {
    assert.ok((await call(tool,args)).isError);
  }
  const flat = await run('simulate_spidron',{theta:0,I:Math.SQRT1_2,includeMesh:true});
  assert.equal(flat.stoppedAt,1);
  assert.deepEqual(flat.indices,[]);
});
test('all public presets run and produce complete, indexable triangles', async () => {
  const {presets} = await run('list_presets',{});
  for (const [preset, x] of Object.entries(presets)) {
    const orbit = await run('compute_orbit',{preset,steps:18});
    assert.equal(orbit.completed,18);
    assert.equal(orbit.points.length,19);
    const m = await run('generate_surface',{preset,steps:4,includeMesh:true});
    assert.equal(m.stoppedBy,null);
    assert.equal(m.triangles, 8*x.parameters.n*x.parameters.N);
    assert.equal(m.indices.length,3*m.triangles);
    assert.equal(m.positions.length,3*m.vertices);
    assert.ok(m.indices.every(i=>i>=0 && i<m.vertices));
    assert.ok(m.positions.every(Number.isFinite));
  }
});
test('sweep agrees with separate calls, accepts legacy desktop JSON without mu', async () => {
  const {presets:{coupled}} = await run('list_presets',{});
  const {data,parameters,initial} = coupled;
  delete parameters.mu;
  const args = {design:{data,parameters},initial,allowNegative:true,steps:15};
  const sweep = await run('sweep_N',{...args,values:[9,10,14]});
  for (const row of sweep.rows) {
    const one = await run('compute_orbit',{...args,parameters:{N:row.N}});
    assert.deepEqual(row.final,one.final);
    if (row.N === 10) assert.ok(Math.abs(one.points[1][0] - .36679447) < 1e-6);
  }
});
test('distinguishes zero-d geometry failure from the signed orbit', async () => {
  const x = await run('generate_surface',{preset:'coupled',initial:{d:0,rho:0},steps:1});
  assert.equal(x.orbitSteps,1);
  assert.equal(x.surfaceSteps,0);
  assert.equal(x.stoppedBy,'geometry');
  assert.equal(x.triangles,0);
});
test('rejects malformed data, unknown fields and excessive output without taking down server', async () => {
  const {presets:{coupled}} = await run('list_presets',{});
  coupled.data.k.pop();
  for (const arg of [{design:coupled,initial:coupled.initial},{parameters:{N:1}},{steps:9000},{file:'x'}]) {
    const r = await call('compute_orbit',arg);
    assert.ok(r.isError);
  }
  assert.equal((await run('compute_orbit',{steps:2})).completed,2);
});
