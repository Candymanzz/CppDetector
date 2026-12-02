'use strict';
const fs=require('fs'),os=require('os'),path=require('path'),cp=require('child_process'),net=require('net'),zlib=require('zlib'),assert=require('assert/strict');
function png(pixels,width,height){
 const crc=b=>{let c=0xffffffff;for(const byte of b){c^=byte;for(let k=0;k<8;k++)c=(c>>>1)^((c&1)?0xedb88320:0);}return (c^0xffffffff)>>>0;};
 const chunk=(name,b)=>{const type=Buffer.from(name),length=Buffer.alloc(4),check=Buffer.alloc(4);length.writeUInt32BE(b.length);check.writeUInt32BE(crc(Buffer.concat([type,b])));return Buffer.concat([length,type,b,check]);};
 const header=Buffer.alloc(13);header.writeUInt32BE(width);header.writeUInt32BE(height,4);header[8]=8;header[9]=2;
 const rows=Buffer.alloc((width*3+1)*height);for(let y=0;y<height;y++)pixels.copy(rows,y*(width*3+1)+1,y*width*3,(y+1)*width*3);
 return Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',header),chunk('IDAT',zlib.deflateSync(rows)),chunk('IEND',Buffer.alloc(0))]);
}
(async()=>{
 const [exe,frames,web]=process.argv.slice(2).map(x=>path.resolve(x));
 const data=fs.mkdtempSync(path.join(os.tmpdir(),'cpp-feature-http-'));
 const listener=net.createServer();await new Promise(r=>listener.listen(0,'127.0.0.1',r));const port=listener.address().port;await new Promise(r=>listener.close(r));
 let child,output='';const base='http://127.0.0.1:'+port;
 const api=async(route,opts,status=200)=>{const r=await fetch(base+route,opts),j=await r.json();assert.equal(r.status,status,JSON.stringify(j));return j;};
 const post=(route,body,status)=>api(route,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)},status);
 const upload=(route,pixels)=>{const form=new FormData();form.append('file',new Blob([png(pixels,384,320)],{type:'image/png'}),'fixture.png');return api(route,{method:'POST',body:form});};
 async function start(){child=cp.spawn(exe,['--frames',frames,'--web',web,'--data',data,'--port',String(port)],{windowsHide:true});child.stdout.on('data',b=>output+=b);child.stderr.on('data',b=>output+=b);for(let i=0;i<100;i++){try{const r=await fetch(base+'/api/state');if(r.ok)return;}catch{}await new Promise(r=>setTimeout(r,100));}throw Error(output);}
 async function stop(){if(child&&child.exitCode===null){const exited=new Promise(r=>child.once('exit',r));child.kill();await exited;}}
 try{
  const ref=Buffer.alloc(384*320*3);let random=42;for(let i=0;i<ref.length;i+=3){random=(Math.imul(random,1664525)+1013904223)>>>0;ref.fill(150+random%80,i,i+3);}
  function shadow(variant){const result=Buffer.from(ref);for(let y=0;y<320;y++)for(let x=0;x<384;x++){const dx=(x-(variant?152:145))/(variant?43:35),dy=(y-(variant?128:140))/(variant?24:35);const delta=65*Math.exp(-.5*(dx*dx+dy*dy));const offset=(y*384+x)*3;for(let c=0;c<3;c++)result[offset+c]=Math.round(result[offset+c]-delta);}return result;}
  const normal=shadow(false),variant=shadow(true);
  await start();await upload('/api/reference_upload?cam=0',ref);
  await post('/api/camera?cam=0',{feature_learning_enabled:true,feature_learning_max_tiles:16,sensitivity:.8,reject_threshold:10,min_blob_area:3});
  const raw=await upload('/api/inspect_upload?cam=0',normal);assert.equal(raw.reject,true);assert.ok(raw.learning_bbox);
  const request={version:raw.ver},saved=await post('/api/learning?cam=0',request),id=saved.accepted_cases[0].id;
  assert.equal(saved.features.ready,true,JSON.stringify(saved));assert.equal((await post('/api/learning?cam=0',request)).accepted_cases[0].id,id);
  const heldOut=await upload('/api/inspect_upload?cam=0',variant);assert.equal(heldOut.learning_engine,'mobilenetv2-local-v1');assert.equal(heldOut.reject,false,JSON.stringify(heldOut.learning_diagnostics));assert.ok(heldOut.raw_anomaly_score>heldOut.anomaly_score);
  await post('/api/learning?cam=0',request,400);
  const defect=Buffer.from(variant);for(let y=124;y<152;y++)for(let x=136;x<164;x++)defect.fill(0,(y*384+x)*3,(y*384+x)*3+3);
  assert.equal((await upload('/api/inspect_upload?cam=0',defect)).reject,true,'new defect on unseen normal shape');
  assert.equal((await api('/api/learning?cam=1')).cases.length,0);
  await post('/api/camera?cam=0',{feature_learning_enabled:false});assert.equal((await api('/api/learning?cam=0')).cases.length,0);
  await post('/api/camera?cam=0',{feature_learning_enabled:true});await stop();await start();
  assert.equal((await api('/api/learning?cam=0')).cases[0].id,id);assert.equal((await upload('/api/inspect_upload?cam=0',variant)).reject,false);
  await api('/api/learning?cam=0&id='+id,{method:'DELETE'});assert.equal((await upload('/api/inspect_upload?cam=0',variant)).reject,true,'deletion restores raw comparison');
  console.log('Feature HTTP passed: unseen shadow accepted, new defect rejected, mode/camera scope, retry/stale, restart and deletion');
 }finally{await stop();assert.equal(path.dirname(path.resolve(data)),path.resolve(os.tmpdir()));assert.ok(path.basename(data).startsWith('cpp-feature-http-'));fs.rmSync(data,{recursive:true});}
})().catch(e=>{console.error(e);process.exitCode=1;});
