// Optional end-to-end check of the private research package.
import assert from 'node:assert/strict';
import {chromium} from 'playwright-core';
import {readFile,writeFile} from 'node:fs/promises';
import {pathToFileURL} from 'node:url';

const browser=await chromium.launch({channel:'chrome',headless:true,args:['--enable-unsafe-swiftshader']});
try {
  const page=await browser.newPage({viewport:{width:1500,height:876}});
  const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  await page.addInitScript(()=>{
    const proto=WebGL2RenderingContext.prototype,draw=proto.drawElements;
    proto.drawElements=function(mode,count,...args) {
      if (mode===this.LINES) window.triangles=count/6;
      return draw.call(this,mode,count,...args);
    };
  });
  await page.goto(pathToFileURL('dist/ODSAT-Research.html').href);
  await page.waitForFunction(()=>document.getElementById('status').hidden);
  await page.waitForTimeout(470);
  async function click(x,y) {
    await page.mouse.click(x,y,{delay:110});
    await page.waitForTimeout(250);
  }
  async function download(x,y) {
    const pending=page.waitForEvent('download',{timeout:5000});
    await click(x,y);
    return readFile(await (await pending).path(),'utf8');
  }
  async function capture(file) {
    await page.mouse.move(900,566);
    await page.waitForTimeout(160);
    await page.screenshot({path:'.odsat/'+file+'.png',clip:{x:0,y:0,width:1500,height:554}});
  }
  for(const [id,x,steps] of [['P1',52,72],['P2n',153,80],['P3',251,72],['P4',355,128]]) {
    await click(92,12);
    await page.evaluate(()=>{window.triangles=0;});
    await click(x,94);
    await page.waitForFunction(n=>window.triangles===n,96*steps,{timeout:5000});
    await capture('closed-'+id);
    await click(355,12);
    await capture('sheet-'+id);
    const svg=await download(1410,44);
    assert.equal(svg.match(/<line /g).length,16+147*steps);
    assert.match(svg,/id="U"[^>]*>\s*<\/g>/);
    assert.match(svg,/id="B"[^>]*>\s*<\/g>/);
    await writeFile('.odsat/'+id+'-sheet.svg',svg);
    await writeFile('.odsat/'+id+'-cell.svg',await download(1260,44));
    console.log(id,steps,96*steps,'faces, SVG has both cuts assigned');
  }
  const saved=JSON.parse(await download(95,128));
  assert.equal(saved.parameters.material.checkpoints.length,128);
  await page.mouse.move(384,295);
  await page.mouse.down();
  await page.waitForTimeout(120);
  await page.mouse.move(384,299,{steps:4});
  await page.waitForTimeout(115);
  await page.mouse.up();
  await page.waitForTimeout(220);
  const changed=JSON.parse(await download(95,128));
  assert.ok(changed.parameters.offsets[0][1]>0);
  await capture('edited-P4');
  const partial=await download(1260,44);
  assert.match(partial,/id="U"[^>]*>\s*<line/);
  assert.match(partial,/id="M"[^>]*>\s*<\/g>/);
  await page.evaluate(()=>{window.triangles=0;});
  await click(238,12);
  await page.waitForTimeout(500);
  assert.equal(await page.evaluate(()=>window.triangles),0,'edited P4 has no complete first ring');
  await click(355,12);
  await click(159,100);
  await click(238,12);
  await page.waitForFunction(()=>window.triangles===12288,null,{timeout:5000});
  await click(26,131);
  await page.waitForFunction(()=>window.triangles>0 && window.triangles<12288,null,{timeout:4500});
  console.log('P4 without checkpoints completed',await page.evaluate(()=>window.triangles/96),'rings');
  assert.deepEqual(errors,[]);
} finally {
  await browser.close();
}
