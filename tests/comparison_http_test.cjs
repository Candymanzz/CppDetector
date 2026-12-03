'use strict';
const fs=require('fs'),path=require('path'),os=require('os'),cp=require('child_process'),net=require('net'),assert=require('assert/strict');
(async()=>{
 const [exe,fixture,frames,web]=process.argv.slice(2).map(p=>path.resolve(p));
 const data=fs.mkdtempSync(path.join(os.tmpdir(),'cpp-comparison-http-'));
 cp.execFileSync(fixture,['--fixtures',data],{windowsHide:true});
 const socket=net.createServer();await new Promise(r=>socket.listen(0,'127.0.0.1',r));const port=socket.address().port;await new Promise(r=>socket.close(r));
 const root='http://127.0.0.1:'+port;let child,output='';
 async function request(route,opts,status=200){const res=await fetch(root+route,opts),body=await res.json();assert.equal(res.status,status,JSON.stringify(body));return body;}
 const post=(route,body,status)=>request(route,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)},status);
 const upload=(route,file)=>{const body=new FormData();body.set('file',new Blob([fs.readFileSync(path.join(data,file))]),file);return request(route,{method:'POST',body});};
 async function start(){child=cp.spawn(exe,['--frames',frames,'--web',web,'--data',data,'--port',String(port)],{windowsHide:true});child.stdout.on('data',b=>output+=b);child.stderr.on('data',b=>output+=b);
  for(let i=0;i<100;i++){try{if((await fetch(root+'/api/state')).ok)return;}catch{}await new Promise(r=>setTimeout(r,100));}throw Error(output);}
 async function stop(){if(child&&child.exitCode===null){const end=new Promise(r=>child.once('exit',r));child.kill();await end;}}
 try{
  await start();await upload('/api/reference_upload?cam=0','base.png');
  const before=(await request('/api/state')).cameras_info[0];
  for(const key of ['comparison_roi_guard_enabled','comparison_paired_enabled','comparison_budget_enabled','comparison_diagnostics_enabled','pose_limits_independent_enabled','comparison_color_enabled'])assert.equal(before[key],false,key);
  await post('/api/camera?cam=0',{comparison_paired_enabled:1},400);
  await post('/api/camera?cam=0',{comparison_max_suppressed_fraction:1.1},400);
  assert.deepEqual((await request('/api/state')).cameras_info[0],before,'invalid settings are atomic');
  await post('/api/camera?cam=0',{comparison_paired_enabled:true,comparison_roi_guard_enabled:true,comparison_diagnostics_enabled:true,
   sensitivity:.7,reject_threshold:10,min_blob_area:3,horizontal_shift_tolerance_mm:30,vertical_shift_tolerance_mm:30,downscale:1});
  const cut=await upload('/api/inspect_upload?cam=0','cut.png');
  assert.equal(cut.comparison.enabled,true);assert.equal(cut.comparison.learning_bypassed,true);
  assert.equal(cut.reject,true);assert.equal(cut.comparison.maps.length,3);
  for(const map of cut.comparison.maps){const res=await fetch(root+map.url);assert.equal(res.status,200);assert.equal(res.headers.get('content-type'),'image/png');assert.ok((await res.arrayBuffer()).byteLength>40);}
  await post('/api/learning?cam=0',{version:cut.ver},400);
  const next=await upload('/api/inspect_upload?cam=0','base.png');assert.equal(next.reject,false);
  assert.equal((await fetch(root+cut.comparison.maps[0].url)).status,409,'maps are version pinned');
  await post('/api/camera?cam=0',{comparison_paired_enabled:false,comparison_budget_enabled:true,comparison_max_suppressed_fraction:0});
  const limited=await upload('/api/inspect_upload?cam=0','cut.png');
  assert.ok(limited.comparison.budget_cells>0,'unpaired relaxation must consume the local budget');
  assert.equal(limited.control_complete,false,'exhausted comparison budget cannot produce a complete verdict');
  assert.equal(limited.reject,true);assert.equal(limited.reason,'comparison_budget_exceeded');
  await post('/api/camera?cam=0',{comparison_paired_enabled:true,comparison_budget_enabled:false});
  await post('/api/camera?cam=0',{comparison_max_suppressed_fraction:.03,positioning_search_radius_px:32,pose_limits_independent_enabled:true,
   horizontal_shift_tolerance_mm:1,vertical_shift_tolerance_mm:1});
  const posed=await upload('/api/inspect_upload?cam=0','shifted.png');
  assert.equal(posed.pose_check.enabled,true);assert.equal(posed.pose_check.reject,true);assert.equal(posed.reason,'pose_tolerance_exceeded');
  assert.ok(Math.abs(posed.applied_shift[0])>5,'image remains compensated beyond manufacturing tolerance');
  await stop();await start();
  let state=(await request('/api/state')).cameras_info;
  assert.equal(state[0].comparison_paired_enabled,true);assert.equal(state[0].comparison_max_suppressed_fraction,.03);
  assert.equal(state[1].comparison_paired_enabled,false,'camera settings are isolated');
  await post('/api/camera?cam=0',{geometric_learning_enabled:true,adaptive_roi_enabled:true});
  state=(await request('/api/state')).cameras_info;
  assert.equal(state[0].comparison_paired_enabled,false,'choosing normal samples exits isolated comparison');
  await post('/api/camera?cam=0',{comparison_paired_enabled:true});
  state=(await request('/api/state')).cameras_info;
  assert.equal(state[0].geometric_learning_enabled,false);assert.equal(state[0].feature_learning_enabled,false);
  await upload('/api/reference_upload?cam=2','color-base.png');
  await post('/api/camera?cam=2',{sensitivity:.8,reject_threshold:22,min_blob_area:20});
  const colorOff=await upload('/api/inspect_upload?cam=2','color-cut.png');assert.equal(colorOff.reject,false);
  await post('/api/camera?cam=2',{comparison_color_enabled:true,comparison_color_threshold:8,comparison_diagnostics_enabled:true});
  const colorOn=await upload('/api/inspect_upload?cam=2','color-cut.png');
  assert.equal(colorOn.reject,true);assert.ok(colorOn.comparison.color_pixels>100);assert.equal(colorOn.comparison.learning_bypassed,true);
  await post('/api/learning?cam=2',{version:colorOn.ver},400);
  assert.equal((await upload('/api/inspect_upload?cam=2','color-base.png')).reject,false);
  await stop();await start();state=(await request('/api/state')).cameras_info;
  assert.equal(state[2].comparison_color_enabled,true);assert.equal(state[2].comparison_color_threshold,8);assert.equal(state[1].comparison_color_enabled,false);
  await post('/api/camera?cam=2',{geometric_learning_enabled:true,adaptive_roi_enabled:true});
  assert.equal((await request('/api/state')).cameras_info[2].comparison_color_enabled,false);
  await post('/api/camera?cam=2',{comparison_color_enabled:true});
  assert.equal((await request('/api/state')).cameras_info[2].geometric_learning_enabled,false);
  assert.ok((await (await fetch(root+'/')).text()).includes('id="comparisonColor"'));
  const html=await (await fetch(root+'/')).text();for(const id of ['comparisonRoiGuard','comparisonPaired','comparisonBudget','comparisonDiagnostics','poseIndependent'])assert.ok(html.includes('id="'+id+'"'));
  console.log('Comparison HTTP passed: defaults, validation, cut, three maps, stale maps, isolated learning, independent pose, restart and mode transitions');
 }finally{await stop();assert.equal(path.dirname(path.resolve(data)),path.resolve(os.tmpdir()));assert.ok(path.basename(data).startsWith('cpp-comparison-http-'));fs.rmSync(data,{recursive:true});}
})().catch(error=>{console.error(error);process.exitCode=1;});
