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
 const [exe,frames,web]=process.argv.slice(2,5).map(x=>path.resolve(x));const joint=process.argv.includes('--color');
 const data=fs.mkdtempSync(path.join(os.tmpdir(),'cpp-geometric-http-'));
 const listener=net.createServer();await new Promise(r=>listener.listen(0,'127.0.0.1',r));const port=listener.address().port;await new Promise(r=>listener.close(r));
 let child,output='';const base='http://127.0.0.1:'+port;
 const api=async(route,opts,status=200)=>{const r=await fetch(base+route,opts),j=await r.json();assert.equal(r.status,status,JSON.stringify(j));return j;};
 const post=(route,body,status)=>api(route,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)},status);
 const upload=(route,pixels)=>{const form=new FormData();form.append('file',new Blob([png(pixels,384,320)],{type:'image/png'}),'fixture.png');return api(route,{method:'POST',body:form});};
 async function start(){child=cp.spawn(exe,['--frames',frames,'--web',web,'--data',data,'--port',String(port)],{windowsHide:true});child.stdout.on('data',b=>output+=b);child.stderr.on('data',b=>output+=b);for(let i=0;i<100;i++){try{const r=await fetch(base+'/api/state');if(r.ok)return;}catch{}await new Promise(r=>setTimeout(r,100));}throw Error(output);}
 async function stop(){if(child&&child.exitCode===null){const exited=new Promise(r=>child.once('exit',r));child.kill();await exited;}}
 try{
  const ref=Buffer.alloc(384*320*3);let random=42;for(let i=0;i<ref.length;i+=3){random=(Math.imul(random,1664525)+1013904223)>>>0;ref.fill(150+random%80,i,i+3);}
  if(joint)for(let i=0;i<ref.length;i+=3)ref[i+2]=ref[i]-40;
  const normal=Buffer.from(ref);for(let y=110;y<175;y++)for(let x=130;x<220;x++){
   const offset=(y*384+x)*3;if(joint)for(let c=0;c<3;c++)normal[offset+c]-=80;else normal.fill(95,offset,offset+3);
  }
  await start();await upload('/api/reference_upload?cam=0',ref);
  await post('/api/camera?cam=0',{geometric_learning_enabled:true},400);
  await post('/api/camera?cam=0',{adaptive_roi_enabled:true,geometric_learning_enabled:true,photometric_enabled:true,sensitivity:.7,reject_threshold:10,min_blob_area:3,...(joint?{comparison_color_enabled:true}:{} )});
  let state=(await api('/api/state')).cameras_info;assert.equal(state[0].geometric_learning_enabled,true);assert.equal(state[0].feature_learning_enabled,false);
  const raw=await upload('/api/inspect_upload?cam=0',normal);assert.equal(raw.control_complete,true);assert.equal(raw.geometric_learning_available,true);assert.equal(raw.reject,true,JSON.stringify({score:raw.score,comparison:raw.comparison,photometric:raw.photometric}));
  const saved=await post('/api/learning?cam=0',{version:raw.ver}),item=saved.accepted_cases[0],id=item.id;
  assert.equal(saved.geometric.ready,true,JSON.stringify(saved));assert.equal(item.coordinate_space_name,'primary-reference');assert.ok(item.scope_bbox.width<384);
  assert.equal((await post('/api/learning?cam=0',{version:raw.ver})).accepted_cases[0].id,id,'idempotent source');
  const thumb=await fetch(base+'/api/learning/image?cam=0&id='+id);assert.equal(thumb.status,200);
  for(let n=0;n<3;n++){const same=await upload('/api/inspect_upload?cam=0',normal);assert.equal(same.reject,false,JSON.stringify(same.learning_diagnostics));assert.equal(same.learning_engine,'geometric-reference-v1');assert.equal(same.score,0);}
  if(joint) {
   assert.equal(state[0].comparison_color_enabled,true);
   const colored=Buffer.from(normal);
   for(let y=125;y<153;y++)for(let x=155;x<183;x++) {
    const offset=(y*384+x)*3,gray=Math.round(.299*normal[offset]+.587*normal[offset+1]+.114*normal[offset+2]);colored.fill(gray,offset,offset+3);
   }
   let color=await upload('/api/inspect_upload?cam=0',colored);
   assert.equal(color.reject,true);assert.ok(color.comparison.color_pixels>100);
   assert.equal(color.comparison.learning_bypassed,false);assert.equal(color.comparison.color_preserved_after_learning,true);
   assert.ok(color.learning_diagnostics.some(d=>d.removed_pixels>0),'geometric normals actually remove luminance differences');
   const accidental=await post('/api/learning?cam=0',{version:color.ver});
   assert.equal((await upload('/api/inspect_upload?cam=0',colored)).reject,true,'even accepting a colour sample cannot erase its colour evidence');
   await api('/api/learning?cam=0&id='+accidental.accepted_cases[0].id,{method:'DELETE'});
   await post('/api/camera?cam=0',{comparison_color_enabled:false});
   assert.equal((await upload('/api/inspect_upload?cam=0',colored)).reject,false,'equal-luminance colour change is missed when only luminance learning remains');
   await post('/api/camera?cam=0',{comparison_color_enabled:true});
   assert.equal((await api('/api/state')).cameras_info[0].geometric_learning_enabled,true,'enabling colour preserves geometry mode');
  }
  await post('/api/learning?cam=0',{version:raw.ver},400);
  const damaged=Buffer.from(normal);for(let y=125;y<153;y++)for(let x=155;x<183;x++)damaged.fill(0,(y*384+x)*3,(y*384+x)*3+3);
  assert.equal((await upload('/api/inspect_upload?cam=0',damaged)).reject,true,'new defect inside normal scope');
  const injected=await upload('/api/inspect_upload?cam=0&defect=1',normal);await post('/api/learning?cam=0',{version:injected.ver},400);
  assert.equal((await api('/api/learning?cam=1')).cases.length,0);
  await post('/api/camera?cam=0',{adaptive_roi_enabled:false});assert.equal((await api('/api/learning?cam=0')).cases.length,0,'legacy list separate');
  await post('/api/camera?cam=0',{adaptive_roi_enabled:true,geometric_learning_enabled:true});await stop();await start();
  if(joint){const settings=(await api('/api/state')).cameras_info[0];assert.equal(settings.comparison_color_enabled,true);assert.equal(settings.geometric_learning_enabled,true);}
  assert.equal((await api('/api/learning?cam=0')).cases[0].id,id);assert.equal((await upload('/api/inspect_upload?cam=0',normal)).reject,false);
  await api('/api/learning?cam=0&id='+id,{method:'DELETE'});assert.equal((await upload('/api/inspect_upload?cam=0',normal)).reject,true,'deletion restores raw rejection');
  console.log('Geometric '+(joint?'and colour ':'')+'HTTP passed: same source accepts, new defect rejects, thumbnail, retry/stale/injected, camera/mode scope, restart and deletion');
 }finally{await stop();assert.equal(path.dirname(path.resolve(data)),path.resolve(os.tmpdir()));assert.ok(path.basename(data).startsWith('cpp-geometric-http-'));fs.rmSync(data,{recursive:true});}
})().catch(e=>{console.error(e);process.exitCode=1;});
