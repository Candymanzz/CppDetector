'use strict';
const fs=require('fs'),os=require('os'),path=require('path'),cp=require('child_process'),assert=require('assert/strict');
const [exe,fixture]=process.argv.slice(2).map(p=>path.resolve(p));
const root=fs.mkdtempSync(path.join(os.tmpdir(),'cpp-inspection-report-'));
try {
 cp.execFileSync(fixture,['--fixtures',root],{windowsHide:true});
 for(const [name,file] of [['000','base.png'],['001','cut.png'],['002','base.png']]){
  const dir=path.join(root,'frames','camera_0',name);fs.mkdirSync(dir,{recursive:true});fs.copyFileSync(path.join(root,file),path.join(dir,'frame.jpg'));
 }
 fs.mkdirSync(path.join(root,'config'),{recursive:true});
 const config=path.join(root,'config','config_frames_52aa31ea.json');
 const settings=JSON.stringify({cameras:[{comparison_paired_enabled:true,comparison_roi_guard_enabled:true,
  sensitivity:.7,reject_threshold:10,min_blob_area:3,horizontal_shift_tolerance_mm:30,vertical_shift_tolerance_mm:30,downscale:1}]});
 fs.writeFileSync(config,settings);
 const output=path.join(root,'report.jsonl');
 const args=['--frames',path.join(root,'frames'),'--data',root,'--report',output,'--camera','0'];
 cp.execFileSync(exe,args,{windowsHide:true});
 const rows=fs.readFileSync(output,'utf8').trim().split('\n').map(JSON.parse);
 assert.equal(rows.length,2);assert.equal(rows[1].metrics.surface_defect_count,0);
 assert.ok(rows[0].metrics.surface_defect_count>0,'known cut produces measurements');
 assert.ok(rows[0].metrics.surface_anomaly_area_px>0);
 for(const row of rows){assert.equal(row.type,'frame');assert.ok(row.wall_ms>0);assert.ok(!row.overlay);assert.ok(!JSON.stringify(row).includes('base64'));}
 const summary=JSON.parse(fs.readFileSync(output+'.summary.json','utf8'));
 assert.equal(summary.frames,2);assert.equal(summary.errors,0);assert.equal(summary.accuracy,null);
 assert.equal(summary.opencv_threads,1,'direct CLI keeps one-thread default');
 assert.equal(summary.cameras[0].reference_frames_skipped,1);
 cp.execFileSync(exe,[...args,'--opencv-threads','2'],{windowsHide:true});
 assert.equal(JSON.parse(fs.readFileSync(output+'.summary.json','utf8')).opencv_threads,2);
 assert.equal(JSON.parse(fs.readFileSync(output+'.manifest.json','utf8')).opencv_threads,2);
 const parallelRows=fs.readFileSync(output,'utf8').trim().split('\n').map(JSON.parse);
 assert.deepEqual(parallelRows.map(r=>[r.frame,r.verdict,r.score,r.metrics.surface_anomaly_area_px]),rows.map(r=>[r.frame,r.verdict,r.score,r.metrics.surface_anomaly_area_px]));
 assert.equal(cp.spawnSync(exe,[...args,'--opencv-threads','0'],{windowsHide:true}).status,1,'reject invalid thread count');
 assert.ok(JSON.parse(fs.readFileSync(output+'.manifest.json','utf8')).state.cameras_info[0].reference);
 assert.equal(fs.readFileSync(config,'utf8'),settings,'report preserves profile');
 const rejects=path.join(output+'.logs','rejects');assert.equal(fs.readdirSync(rejects).length,0,'no image artifacts');
 cp.execFileSync(exe,[...args,'--limit','1'],{windowsHide:true});
 assert.equal(fs.readFileSync(output,'utf8').trim().split('\n').length,1);
 fs.writeFileSync(path.join(root,'frames','camera_0','002','frame.jpg'),'broken');
 const failed=cp.spawnSync(exe,args,{windowsHide:true,encoding:'utf8'});assert.equal(failed.status,1);
 const errors=fs.readFileSync(output,'utf8').trim().split('\n').map(JSON.parse);
 assert.equal(errors[1].type,'error');assert.ok(errors[1].error);
 console.log('Report passed: real inspection, geometry, clean frame, manifest, summary, limit, decode error, no image artifacts');
}finally{
 assert.equal(path.dirname(path.resolve(root)),path.resolve(os.tmpdir()));assert.ok(path.basename(root).startsWith('cpp-inspection-report-'));
 fs.rmSync(root,{recursive:true,force:true});
}
