import assert from 'node:assert/strict';
import {pathToFileURL} from 'node:url';
import {readFile,writeFile} from 'node:fs/promises';
import {chromium} from 'playwright-core';

const browser=await chromium.launch({channel:'chrome',headless:true,args:['--enable-unsafe-swiftshader']});
try {
  const page=await browser.newPage({viewport:{width:1500,height:876}});
  const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  await page.addInitScript(()=>{
    const proto=WebGL2RenderingContext.prototype;
    const draw=proto.drawElements;
    proto.drawElements=function(mode,count,...args) {
      if (mode===this.LINES) window.faces=count/6;
      return draw.call(this,mode,count,...args);
    };
  });
  await page.goto(pathToFileURL('dist/ODSAT.html').href);
  await page.waitForFunction(()=>document.getElementById('status').hidden);
  const wait=(ms=210)=>page.waitForTimeout(ms);
  await wait(500);
  async function click(x,y) {
    await page.mouse.click(x,y,{delay:125});
    await wait();
  }
  async function drag(x,y,u,v) {
    await page.mouse.move(x,y);
    await page.mouse.down();
    await wait(110);
    await page.mouse.move(u,v,{steps:8});
    await wait();
    await page.mouse.up();
    await wait();
  }
  async function capture(name) {
    await page.mouse.move(750,565);
    await wait();
    await page.screenshot({path:'.odsat/'+name+'.png',clip:{x:0,y:0,width:1500,height:554}});
  }
  async function download(x,y,name) {
    const pending=page.waitForEvent('download',{timeout:6000});
    await click(x,y);
    const file=await pending;
    assert.equal(file.suggestedFilename(),name);
    const text=await readFile(await file.path(),'utf8');
    await writeFile('.odsat/'+name,text);
    return text;
  }
  async function design(system) {
    return JSON.parse(await download(98,129,system+'.json'));
  }
  async function svg(system,full,count,unknown=false) {
    const xml=await download(full?1410:1260,44,system+(full?'-crease-pattern.svg':'-module.svg'));
    const meta=await page.evaluate(source=>{
      const doc=new DOMParser().parseFromString(source,'image/svg+xml');
      const coords=Array.from(doc.querySelectorAll('line'),line=>
        ['x1','y1','x2','y2'].map(key=>Number(line.getAttribute(key))));
      return {system:doc.documentElement.getAttribute('data-system'),
        count:coords.length,finite:coords.flat().every(Number.isFinite),
        unique:new Set(coords.map(([x,y,u,v])=>[[x,y],[u,v]].sort().join('/'))).size,
        folds:['M','V','U','B'].map(id=>doc.querySelectorAll('#'+id+' line').length)};
    },xml);
    assert.equal(meta.system,system);
    assert.equal(meta.count,count);
    assert.equal(meta.unique,count);
    assert.ok(meta.finite && meta.folds[0] && meta.folds[1] && meta.folds[3]);
    assert.equal(meta.folds[2]>0,unknown);
  }
  async function load(value) {
    await click(96,12);
    await click(96,44);
    const picker=page.waitForEvent('filechooser',{timeout:5500});
    await click(501,138);
    await (await picker).setFiles({name:'design.json',mimeType:'application/json',buffer:Buffer.from(JSON.stringify(value))});
    await wait(380);
    await click(31,178);
    await click(355,12);
  }
  async function analysis(faces,name) {
    await page.evaluate(()=>{window.faces=0;});
    await click(238,12);
    await page.waitForFunction(n=>window.faces===n,faces,{timeout:6000});
    await capture(name);
    await click(355,12);
  }
  await click(355,12);
  await click(110,48); await click(110,94);
  await capture('maxwell-editor');
  const tube=await design('maxwell');
  assert.equal(tube.parameters.alphaDeg,38);
  await svg('maxwell',false,23);
  await svg('maxwell',true,569);
  await drag(633,344,648,344);
  const edited=await design('maxwell');
  assert.ok(edited.parameters.alphaDeg>38);
  await click(158,102);
  assert.deepEqual(await design('maxwell'),tube);
  await click(119,162);
  await capture('maxwell-incomplete');
  await svg('maxwell',true,752,true);
  await analysis(360,'maxwell-from-editor');
  await click(110,48); await click(110,117);
  await capture('spidron-editor');
  const spidron=await design('spidron');
  assert.equal(spidron.parameters.s,.72);
  await svg('spidron',false,16);
  await svg('spidron',true,76);
  await drag(718,179,702,199);
  const inner=await design('spidron');
  assert.ok(inner.parameters.s<.72);
  assert.notEqual(inner.parameters.rotation,.35);
  await capture('spidron-drag');
  await click(158,102);
  assert.deepEqual(await design('spidron'),spidron);
  await click(89,163);
  await analysis(40,'spidron-from-editor');
  await load(tube);
  assert.deepEqual(await design('maxwell'),tube);
  await load(inner);
  assert.deepEqual(await design('spidron'),inner);
  await load({...tube,steps:-5});
  assert.deepEqual(await design('spidron'),inner);
  await load({...tube,parameters:{...tube.parameters,N:4.1}});
  assert.deepEqual(await design('spidron'),inner);
  await click(110,48); await click(110,75);
  assert.equal(JSON.parse(await download(96,135,'origami.json')).parameters.N,12);
  assert.deepEqual(errors,[]);
  console.log('Passed Maxwell and Spidron drags, undo, SVG, incomplete folds, shared 3D settings and JSON reload.');
} finally {
  await browser.close();
}
