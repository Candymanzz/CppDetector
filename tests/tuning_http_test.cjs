'use strict';
const fs=require('fs'),path=require('path'),os=require('os'),cp=require('child_process'),net=require('net'),assert=require('assert/strict');
(async()=>{
 const [exe,fixture,web]=process.argv.slice(2).map(p=>path.resolve(p)),data=fs.mkdtempSync(path.join(os.tmpdir(),'cpp-tuning-http-'));
 cp.execFileSync(fixture,['--fixtures',data],{windowsHide:true});
 const socket=net.createServer();await new Promise(r=>socket.listen(0,'127.0.0.1',r));const port=socket.address().port;await new Promise(r=>socket.close(r));
 const root='http://127.0.0.1:'+port;let child,output='';
 async function request(route,body,status=200){const res=await fetch(root+route,body===undefined?{}:{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)}),json=await res.json();assert.equal(res.status,status,JSON.stringify(json));return json;}
 async function start(){child=cp.spawn(exe,['--frames',path.join(data,'frames'),'--web',web,'--data',data,'--port',String(port)],{windowsHide:true});child.stdout.on('data',b=>output+=b);child.stderr.on('data',b=>output+=b);
  for(let i=0;i<100;i++){try{if((await fetch(root+'/api/state')).ok)return;}catch{}await new Promise(r=>setTimeout(r,50));}throw Error(output);}
 async function stop(){if(child&&child.exitCode===null){const end=new Promise(r=>child.once('exit',r));child.kill();await end;}}
 async function finish(){for(let i=0;i<500;i++){const job=await request('/api/tuning/job?cam=3');if(job.state!=='running')return job;await new Promise(r=>setTimeout(r,10));}throw Error('timeout');}
 try{
  await start();await request('/api/reference?cam=3&frame=reference',{});
  await request('/api/camera?cam=3',{sensitivity:.5,reject_threshold:100,shift_tolerance_x:0,shift_tolerance_y:0,min_blob_area:3,label_tracking_enabled:false});
  const state=await request('/api/state'),profile=path.join(data,'config/config_frames_52aa31ea.json'),before=fs.readFileSync(profile),reference=(await request('/api/tuning?cam=3')).reference_fingerprint;
  assert.equal((await request('/api/tuning?cam=3')).frames.length,3);
  await request('/api/tuning/labels?cam=3',{reference_fingerprint:reference,labels:[{frame:'good',label:'good',source:'inspection'},{frame:'bad',label:'bad',regions:[[108,108,14,12]]}]});
  assert.equal((await request('/api/tuning?cam=3')).labels.good.source,'inspection');assert.equal((await request('/api/tuning?cam=3')).labels.bad.source,'manual');
  await request('/api/tuning/labels?cam=3',{reference_fingerprint:reference,labels:[{frame:'good',label:'good',source:'invalid'}]},400);
  await request('/api/tuning/preview?cam=3',{reference_fingerprint:reference,frames:Array(21).fill('good')},400);
  await request('/api/tuning/start?cam=3',{reference_fingerprint:reference,max_trials:1.5},400);
  await request('/api/tuning/apply?cam=3',{id:'fake'},400);
  await request('/api/tuning/start?cam=3',{reference_fingerprint:reference,max_trials:1,max_mean_ms:1000});const job=await finish();assert.equal(job.state,'ready',JSON.stringify(job));
  assert.equal(job.baseline.missed_defects,1);assert.equal(job.result.errors,0);assert.ok(job.result.rows.find(r=>r.frame==='bad').region_pixels[0]>=3);
  assert.deepEqual(fs.readFileSync(profile),before,'search is isolated from persisted settings');assert.deepEqual(await request('/api/state'),state,'search is isolated from last result');
  const proposed=await request('/api/tuning/preview?cam=3',{reference_fingerprint:reference,frames:['same-bad','bad'],proposal_id:job.id});assert.equal(proposed.rows[0].verdict,'OK');assert.equal(proposed.rows[1].verdict,'REJECT');
  await request('/api/tuning/apply?cam=4',{id:job.id},400);
  assert.equal((await request('/api/tuning/apply?cam=3',{id:job.id})).applied,true);
  const after=(await request('/api/state')).cameras_info;assert.notEqual(after[3].reject_threshold,100);assert.deepEqual(after[4],state.cameras_info[4]);
  await stop();await start();assert.equal((await request('/api/tuning?cam=3')).labels.bad.label,'bad');assert.equal((await request('/api/tuning?cam=3')).labels.good.source,'inspection');assert.equal((await request('/api/state')).cameras_info[3].reject_threshold,after[3].reject_threshold);
  const html=await (await fetch(root+'/')).text();assert.ok(html.includes('id="autoTune"'));assert.ok(html.includes('tuning.js'));assert.ok((await fetch(root+'/tuning.js')).ok);
  console.log('Tuning HTTP: validation, exact region evidence, isolated background search, proposal preview, explicit camera-scoped Apply and restart passed');
 }finally{await stop();assert.equal(path.dirname(path.resolve(data)),path.resolve(os.tmpdir()));assert.ok(path.basename(data).startsWith('cpp-tuning-http-'));fs.rmSync(data,{recursive:true});}
})().catch(e=>{console.error(e);process.exitCode=1;});
