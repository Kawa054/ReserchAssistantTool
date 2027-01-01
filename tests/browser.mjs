// Exercise compiled ImGui at a fixed viewport. No DOM replacements for the UI.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { pathToFileURL } from 'node:url';
import { chromium } from 'playwright-core';

const browser = await chromium.launch({channel:'chrome', headless:true, args:['--enable-unsafe-swiftshader']});
try {
  const page = await browser.newPage({viewport:{width:1500,height:876}});
  const errors = [];
  page.on('pageerror', err=>errors.push(err.message));
  page.on('console', msg=>{
    if (msg.type()==='error' || /GL_INVALID|SHADER ERROR/.test(msg.text())) errors.push(msg.text());
  });
  const base = 'https://preview.test/ReserchAssistantTool/';
  const requests = [];
  // Serve the exact Pages files beneath a repository prefix, without network access.
  await page.route('**/*', route=>{
    const url = route.request().url();
    if (url.startsWith('file:')) return route.continue();
    requests.push(url);
    if (!url.startsWith(base)) return route.abort();
    return route.fulfill({path:'.odsat/site/' + (url.slice(base.length) || 'index.html')});
  });
  await page.addInitScript(() => {
    window.edgeCount = 0;
    const proto = WebGL2RenderingContext.prototype;
    const draw = proto.drawElements;
    proto.drawElements = function(mode,count,...args) {
      if (mode === this.LINES) window.edgeCount = count;
      return draw.call(this,mode,count,...args);
    };
  });
  async function ready() {
    await page.waitForFunction(()=>document.getElementById('status').hidden, null, {timeout:12000});
    await page.waitForTimeout(450);
  }
  async function click(x,y) {
    await page.mouse.click(x,y,{delay:105});
    await page.waitForTimeout(240);
  }
  async function expectFaces(n) {
    await page.waitForFunction(count=>window.edgeCount===count,6*n,{timeout:6000});
  }
  async function capture(name) {
    await page.mouse.move(811,565);
    await page.waitForTimeout(150);
    await page.screenshot({path:'.odsat/'+name+'.png'});
    await page.screenshot({path:'.odsat/close-'+name+'.png',clip:{x:910,y:96,width:551,height:398}});
  }
  await page.goto(base);
  await ready();
  assert.deepEqual(requests.map(url=>url.slice(base.length)).sort(),['','odsat.js','odsat.wasm']);
  await click(96,44); // data
  await click(93,98); // coupled
  await click(31,178); // load
  await click(238,12); // analysis
  await click(44,165); // grid
  await page.screenshot({path:'.odsat/grid.png'});
  await click(142,82); // click mode
  await click(540,230);
  // 20 iterations, four rings of ten modules, two triangles per module.
  await page.waitForFunction(()=>window.edgeCount === 20*4*10*2*6, null, {timeout:12000});
  await page.mouse.move(1120,300);
  await page.mouse.down();
  await page.mouse.move(1240,236,{steps:12});
  await page.mouse.up();
  await page.waitForTimeout(200);
  await page.screenshot({path:'.odsat/analysis.png'});
  await click(110,51);
  await click(110,107); // Maxwell, three complete rings
  await expectFaces(360);
  await capture('maxwell-lit');
  await click(515,230); // first ring on the timeline
  await expectFaces(120);
  await click(118,83); // requested fourth ring fails, no partial geometry
  await expectFaces(360);
  await click(110,51);
  await click(110,128); // Spidron
  await expectFaces(48);
  await capture('spidron-lit');
  await page.mouse.move(168,450);
  await page.mouse.wheel(0,1520);
  await page.waitForTimeout(540);
  const objDownload = page.waitForEvent('download',{timeout:5500});
  await click(51,524);
  const obj = await readFile(await (await objDownload).path(),'utf8');
  assert.equal(obj.match(/^v /gm)?.length,28);
  assert.equal(obj.match(/^f /gm)?.length,48);
  assert.doesNotMatch(obj,/\b(nan|inf)\b/i);
  await click(31,468);
  await page.mouse.move(168,450);
  await page.mouse.wheel(0,1520);
  await page.waitForTimeout(540);
  await page.screenshot({path:'.odsat/lighting-controls.png'});
  await page.mouse.wheel(0,-2000);
  await page.waitForTimeout(540);
  await page.mouse.move(1000,292);
  await page.mouse.down();
  await page.mouse.move(1430,310,{steps:18});
  await page.mouse.up();
  await capture('spidron-rotated');
  await click(516,278); // change initial point on the phase plot
  await page.waitForFunction(()=>window.edgeCount>0 && window.edgeCount<48*6,null,{timeout:5000});
  await click(110,51);
  await click(110,83); // back to annular design
  await click(355,12); // editor
  const download = page.waitForEvent('download',{timeout:5500});
  await click(95,134);
  const file = await download;
  const data = JSON.parse(await readFile(await file.path(),'utf8'));
  assert.equal(data.parameters.n,4);
  assert.equal(data.parameters.N,10);
  assert.deepEqual(data.data.k,[1,0,1,0]);
  await click(95,12);
  await click(96,44);
  const picker = page.waitForEvent('filechooser',{timeout:5500});
  await click(504,138);
  await (await picker).setFiles('dataset/data1_default_origami_asymmetry.json');
  await page.waitForTimeout(360);
  await click(31,178);
  await click(355,12);
  const second = page.waitForEvent('download',{timeout:5500});
  await click(95,134);
  const legacy = JSON.parse(await readFile(await (await second).path(),'utf8'));
  assert.equal(legacy.parameters.n,3);
  assert.equal(legacy.parameters.mu,0);
  assert.equal(legacy.data.l_R[1],0.9);
  await page.goto(pathToFileURL('dist/ODSAT.html').href);
  await ready();
  await click(234,12);
  assert.equal(await page.evaluate(()=>window.edgeCount),0,'no dummy geometry before analysis');
  await click(110,51);
  await click(110,107);
  await expectFaces(360);
  assert.deepEqual(errors,[]);
  console.log('Passed Pages, three WebGL systems, partial rings, OBJ, phase click, JSON round trip, legacy import and offline preview.');
} finally {
  await browser.close();
}
