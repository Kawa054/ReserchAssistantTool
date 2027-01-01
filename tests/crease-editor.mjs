// Exercise the same C++ ImGui canvas and browser downloads as the public build.
import assert from 'node:assert/strict';
import { pathToFileURL } from 'node:url';
import { readFile, writeFile } from 'node:fs/promises';
import { chromium } from 'playwright-core';

const browser = await chromium.launch({channel:'chrome',headless:true,args:['--enable-unsafe-swiftshader']});
try {
  const page = await browser.newPage({viewport:{width:1500,height:876}});
  const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  await page.goto(pathToFileURL('dist/ODSAT.html').href);
  await page.waitForFunction(()=>document.getElementById('status').hidden);
  await page.waitForTimeout(450);
  async function click(x,y) {
    await page.mouse.click(x,y,{delay:95});
    await page.waitForTimeout(140);
  }
  async function capture(name) {
    await page.mouse.move(750,565);
    await page.waitForTimeout(120);
    await page.screenshot({path:'.odsat/'+name+'.png',clip:{x:0,y:0,width:1500,height:554}});
  }
  async function download(x,y,name) {
    const pending = page.waitForEvent('download',{timeout:5500});
    await click(x,y);
    const file=await pending;
    assert.equal(file.suggestedFilename(),name);
    return readFile(await file.path(),'utf8');
  }
  async function svg(x,name,layout,modules,rings) {
    const xml=await download(x,44,name);
    const meta=await page.evaluate(source=>{
      const doc=new DOMParser().parseFromString(source,'image/svg+xml');
      const root=doc.documentElement;
      const lines=Array.from(doc.querySelectorAll('line'));
      const coords=lines.map(line=>['x1','y1','x2','y2'].map(k=>Number(line.getAttribute(k))));
      return {
        layout:root.getAttribute('data-layout'),modules:Number(root.getAttribute('data-modules')),
        rings:Number(root.getAttribute('data-rings')),count:lines.length,
        finite:coords.flat().every(Number.isFinite),valleys:doc.querySelectorAll('#V line').length,
        mountains:doc.querySelectorAll('#M line').length,
        labels:doc.querySelectorAll('text,circle').length,
        unique:new Set(coords.map(([x,y,a,b])=>[[x,y],[a,b]].sort().join('/'))).size,
      };
    },xml);
    assert.equal(meta.layout,layout);
    assert.equal(meta.modules,modules);
    assert.equal(meta.rings,rings);
    assert.ok(meta.finite && meta.count>0);
    assert.equal(meta.unique,meta.count);
    assert.equal(meta.labels,0);
    await writeFile('.odsat/'+name,xml);
    return meta;
  }
  await click(355,12);
  await capture('module-default');
  // Labels are drawn inside the canvas. Check that hiding them changes the
  // module itself, and that a length field highlights its corresponding edge.
  const moduleClip={x:338,y:137,width:607,height:414};
  const modulePixels=()=>page.screenshot({clip:moduleClip});
  const labeled=await modulePixels();
  await click(598,44);
  assert.ok(!(await modulePixels()).equals(labeled),'edge notation toggle');
  await click(598,44);
  await page.mouse.move(60,335);
  await page.waitForTimeout(180);
  assert.ok(!(await modulePixels()).equals(labeled),'highlight L on input hover');
  await page.screenshot({path:'.odsat/module-focus-L.png',clip:{x:0,y:0,width:950,height:554}});
  const before=JSON.parse(await download(96,135,'origami.json'));
  await click(552,434); await click(176,409); // ℓ_{0,L} badge, then L button
  await click(552,255); await click(291,409); // ℓ_{0,R} badge, then R button
  await click(221,435); // middle M -> V
  await capture('module-assigned');
  const unit=await svg(1260,'module.svg','periodic',1,1);
  assert.equal(unit.count,12);
  assert.equal(unit.valleys,4);
  assert.equal(unit.mountains,2);
  const sheet=await svg(1410,'crease-pattern.svg','periodic',12,10);
  assert.equal(sheet.count,24+12*3*30+15);
  assert.ok(sheet.valleys>0 && sheet.mountains>0);
  await page.mouse.move(642,344);
  await page.mouse.down();
  await page.mouse.move(677,312,{steps:12});
  await page.mouse.up();
  await page.waitForTimeout(280);
  await capture('module-drag');
  const edited=JSON.parse(await download(96,135,'origami.json'));
  assert.notDeepEqual(edited.data.l_L,before.data.l_L);
  assert.notEqual(edited.data.l_L[0],edited.data.l_R[0]);
  assert.equal(edited.data.sigma[1],'V');
  assert.equal(edited.creases.L[0],'V');
  assert.equal(edited.creases.R[0],'V');
  await click(157,105); // undo
  const undo=JSON.parse(await download(96,135,'origami.json'));
  assert.deepEqual(undo.data.l_L,before.data.l_L);
  await click(88,409); // apply g after step 0
  const changed=JSON.parse(await download(96,135,'origami.json'));
  assert.deepEqual(changed.data.k,[1,0,0]);
  assert.deepEqual(changed.data.l_L,before.data.l_L);
  await svg(1260,'module-schematic.svg','schematic',1,1);
  await click(392,97); // explicitly use the new dimensions
  await capture('module-connected');
  await svg(1410,'crease-pattern.svg','periodic',12,10);
  const design=await download(96,135,'origami.json');
  await writeFile('.odsat/crease-example.json',design);
  await click(96,12);
  await click(96,44);
  const picker=page.waitForEvent('filechooser',{timeout:5000});
  await click(501,138);
  await (await picker).setFiles({name:'edited.json',mimeType:'application/json',buffer:Buffer.from(design)});
  await page.waitForTimeout(350);
  await click(31,178);
  await click(355,12);
  assert.deepEqual(JSON.parse(await download(96,135,'origami.json')),JSON.parse(design));
  await svg(1260,'module.svg','periodic',1,1);
  assert.deepEqual(errors,[]);
  console.log('Passed crease editing, mirrored seams, undo, g connectivity, both SVG exports and JSON round trip.');
} finally {
  await browser.close();
}
