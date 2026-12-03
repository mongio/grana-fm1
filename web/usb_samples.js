/* SPDX-License-Identifier: GPL-3.0-only */
/* WAV PCM/float files are read in slices. Browser codecs handle compressed inputs. */
const UsbSamples = (() => {
  const validRates = [11025, 22050, 44100, 48000, 96000];
  const view = async (blob, start, end) => new DataView(await blob.slice(start, end).arrayBuffer());
  const tag = (v, i) => String.fromCharCode(...new Uint8Array(v.buffer, v.byteOffset + i, 4));
  async function inspect(file) {
    if (file.size < 12) return null;
    const top = await view(file, 0, 12);
    if (tag(top, 0) !== 'RIFF' || tag(top, 8) !== 'WAVE') return null;
    const end = 8 + top.getUint32(4, true);
    if (end > file.size) throw Error('WAV incompleto');
    let fmt;
    for (let at=12; at+8<=end;) {
      const h=await view(file, at, at+8), name=tag(h,0), size=h.getUint32(4,true);
      at+=8;
      if (at+size>end) throw Error('Blocco WAV incompleto');
      if (name==='fmt ' && size>=16) {
        const f=await view(file,at,at+16);
        fmt={type:f.getUint16(0,true), channels:f.getUint16(2,true), rate:f.getUint32(4,true),
             stride:f.getUint16(12,true), bits:f.getUint16(14,true)};
      }
      if (name==='data' && fmt && size) {
        if (![1,3].includes(fmt.type)) return null;
        if (!fmt.rate || !fmt.channels || fmt.channels>32 ||
            ![8,16,24,32].includes(fmt.bits) || (fmt.type===3 && fmt.bits!==32) ||
            fmt.stride!==fmt.channels*fmt.bits/8 || size%fmt.stride) throw Error('Formato WAV non valido');
        return {...fmt, offset:at, frames:size/fmt.stride};
      }
      at+=size+(size%2);
    }
    throw Error('Dati audio WAV mancanti');
  }
  function header(frames,rate,channels) {
    const size=frames*channels*2;
    if (size+36>0xffffffff) throw Error('Il risultato supera il limite RIFF WAV di 4 GB');
    const data=new Uint8Array(44), v=new DataView(data.buffer);
    for (const [at,s] of [[0,'RIFF'],[8,'WAVEfmt '],[36,'data']]) data.set(new TextEncoder().encode(s),at);
    for (const [at,n] of [[4,36+size],[16,16],[24,rate],[28,rate*channels*2],[40,size]]) v.setUint32(at,n,true);
    for (const [at,n] of [[20,1],[22,channels],[32,channels*2],[34,16]]) v.setUint16(at,n,true);
    return data;
  }
  function sample(v,p,f) {
    if (f.type===3) return v.getFloat32(p,true) || 0;
    if (f.bits===8) return (v.getUint8(p)-128)/128;
    if (f.bits===16) return v.getInt16(p,true)/32768;
    if (f.bits===32) return v.getInt32(p,true)/2147483648;
    return (v.getInt16(p+1,true)*256+v.getUint8(p))/8388608;
  }
  function filter(rate,outRate) {
    const kernel=[], cutoff=Math.min(1,outRate/rate);
    for (let p=0;p<256;p++) {
      const phase=[], fraction=p/256;
      let sum=0;
      for (let j=-15;j<=16;j++) {
        const x=j-fraction;
        const w=Math.abs(x)>=16 ? 0 : (0.5+0.5*Math.cos(Math.PI*x/16)) *
              (x===0 ? cutoff : Math.sin(Math.PI*x*cutoff)/(Math.PI*x));
        phase.push(w); sum+=w;
      }
      kernel.push(phase.map(v=>v/sum));
    }
    return kernel;
  }
  async function convert(file,profile,write,progress=()=>{}) {
    const f=await inspect(file);
    const compatible=f && f.type===1 && [8,16,24].includes(f.bits) && f.channels<=2 && validRates.includes(f.rate);
    if (profile==='auto' && compatible) {
      for (let i=0;i<file.size;i+=1048576) {
        await write(file.slice(i,i+1048576)); progress(Math.min(1,(i+1048576)/file.size));
      }
      return 'WAV originale compatibile';
    }
    const rate=profile==='light'?22050:44100;
    let frames,channels,read,sourceRate;
    if (f) {
      sourceRate=f.rate; frames=f.frames; channels=profile==='light'||f.channels>2?1:f.channels;
      read=async(first,count)=>{
        const v=await view(file,f.offset+first*f.stride,f.offset+(first+count)*f.stride);
        const pcm=new Float32Array(count*channels);
        for (let i=0;i<count;i++) for (let ch=0;ch<f.channels;ch++) {
          const s=sample(v,i*f.stride+ch*f.bits/8,f);
          if (channels===1) pcm[i]+=s/f.channels; else pcm[i*channels+ch]=s;
        }
        return pcm;
      };
    } else {
      const ctx=new OfflineAudioContext(2,1,rate);
      const audio=await ctx.decodeAudioData(await file.arrayBuffer());
      sourceRate=audio.sampleRate; frames=audio.length; channels=profile==='light'||audio.numberOfChannels>2 ? 1:audio.numberOfChannels;
      read=async(first,count)=>{
        const pcm=new Float32Array(count*channels);
        for (let ch=0;ch<audio.numberOfChannels;ch++) {
          const a=audio.getChannelData(ch);
          for (let i=0;i<count;i++) {
            if (channels===1) pcm[i]+=a[first+i]/audio.numberOfChannels; else pcm[i*channels+ch]=a[first+i];
          }
        }
        return pcm;
      };
    }
    const step=sourceRate/rate, length=Math.max(1,Math.round(frames/step));
    const kernel=step===1 ? null:filter(sourceRate,rate);
    await write(header(length,rate,channels));
    for (let base=0;base<length;base+=8192) {
      const n=Math.min(8192,length-base), first=Math.max(0,Math.floor(base*step)-15);
      const end=Math.min(frames,Math.floor((base+n-1)*step)+17);
      const pcm=await read(first,end-first), bytes=new Uint8Array(n*channels*2), dv=new DataView(bytes.buffer);
      for (let i=0;i<n;i++) {
        const pos=(base+i)*step, idx=Math.floor(pos), coeff=kernel?.[Math.floor((pos-idx)*256)];
        for (let ch=0;ch<channels;ch++) {
          let s=0;
          if (!coeff) s=pcm[(idx-first)*channels+ch];
          else for (let j=0;j<32;j++) {
            const at=Math.max(0,Math.min(frames-1,idx+j-15));
            s+=pcm[(at-first)*channels+ch]*coeff[j];
          }
          dv.setInt16((i*channels+ch)*2,Math.max(-32768,Math.min(32767,Math.round(s*32768))),true);
        }
      }
      await write(bytes); progress((base+n)/length);
    }
    return 'WAV PCM 16 bit · '+rate+' Hz · '+(channels===1?'mono':'stereo');
  }
  return {convert,inspect,header};
})();
if (typeof module!=='undefined' && module.exports) module.exports=UsbSamples;
