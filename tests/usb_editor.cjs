/* SPDX-License-Identifier: GPL-3.0-only */
const assert=require('node:assert/strict');
const {convert,inspect,header}=require('../web/usb_samples.js');
(async()=>{
  const length=131077, data=new Uint8Array(length*4), view=new DataView(data.buffer);
  for(let i=0;i<length;i++){
    const a=12000*Math.sin(i/30);
    view.setInt16(i*4,a,true); view.setInt16(i*4+2,-a,true);
  }
  const wav=new Blob([header(length,48000,2),data]);
  for(const [profile,hz,channels] of [['auto',48000,2],['standard',44100,2],['light',22050,1]]){
    const chunks=[]; await convert(wav,profile,c=>chunks.push(c)); const output=new Blob(chunks);
    const fmt=await inspect(output);assert.equal(fmt.rate,hz);assert.equal(fmt.channels,channels);
    assert.equal(fmt.frames,Math.round(length*hz/48000));const buf=Buffer.from(await output.arrayBuffer());
    if(profile==='auto')assert.deepEqual(buf,Buffer.from(await wav.arrayBuffer()));
    if(profile==='light')assert.ok(buf.subarray(fmt.offset).every(v=>v===0));
    if(profile==='standard') {
      for(let i=1;i<fmt.frames-1;i+=97)assert.ok(Math.abs(buf.readInt16LE(fmt.offset+4*i)-12000*Math.sin(i*48000/44100/30))<10);
    }
    console.log(profile,fmt.frames,hz,channels,'OK');
  }
  const bad=new Blob([header(1000,44100,1)]); await assert.rejects(inspect(bad));
})().catch(err=>{console.error(err);process.exit(1);});
