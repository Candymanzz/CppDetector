'use strict';
const fs=require('fs'),path=require('path'),vm=require('vm'),assert=require('assert/strict');
const elements=new Map(),requests=[],timers=new Map();let sequence=0,job={state:'none'},holdLabels=null,holdPreview=null;
function element(){return {value:'',children:[],listeners:{},style:{},disabled:false,hidden:false,textContent:'',width:200,height:100,
 classList:{add(){},remove(){}},setAttribute(){},focus(){},append(...children){this.children.push(...children);},replaceChildren(...children){this.children=children;},
 addEventListener(type,fn){(this.listeners[type]??=[]).push(fn);},async fire(type,event={}){if(type==='click'&&this.disabled)return;for(const fn of this.listeners[type]||[])await fn({stopPropagation(){},preventDefault(){},...event});},
 getContext(){return new Proxy({},{get:()=>()=>{}});},getBoundingClientRect(){return {left:0,top:0,width:200,height:100};},setPointerCapture(){}};}
const el=id=>{if(!elements.has(id))elements.set(id,element());return elements.get(id);},frames=Array.from({length:25},(_,i)=>'f'+i),saved={};
el('tuningView').value='before';el('tuningTimeLimit').value='80';
const state={cam:3,cams:Array.from({length:10},()=>({})),cameraBatches:{}};
async function post(route,body){requests.push({route,body:structuredClone(body)});
 if(route.includes('/labels')){if(holdLabels)await holdLabels;for(const e of body.labels)saved[e.frame]=structuredClone(e);return {saved:true};}
 if(route.includes('/preview')){if(holdPreview)await holdPreview;return {rows:body.frames.map(frame=>({frame,verdict:frame==='f1'?'REJECT':frame==='f2'?'NOT_INSPECTED':'OK',control_complete:frame!=='f2',score:2,ms:40,zones:[],image_fingerprint:frame+'hash'}))};}
 if(route.includes('/start'))return job={id:'j1',state:'running',phase:'Поиск',tested:1,max_trials:64,frame_done:0,frame_total:20};
 if(route.includes('/apply')){job={...job,state:'applied'};return {applied:true,params:{reject_threshold:10}};}
 if(route.includes('/cancel'))return job={...job,state:'cancelled'};
 throw Error(route);
}
const context=vm.createContext({document:{createElement:element,body:element()},window:{addEventListener(){}},$:el,S:state,
 Image:class{constructor(){this.naturalWidth=200;this.naturalHeight=100;}set src(value){this.onload?.();}},structuredClone,console,
 fmt:(v,n)=>Number(v||0).toFixed(n),saveParams:async()=>true,reloadState:async()=>{},toast(){},post,
 api:async route=>route.includes('/job')?structuredClone(job):{reference_fingerprint:'ref3',frames,labels:structuredClone(saved)},
 setTimeout(fn){const id=++sequence;timers.set(id,fn);return id;},clearTimeout(id){timers.delete(id);}});
vm.runInContext(fs.readFileSync(path.resolve(process.argv[2]||path.join(__dirname,'../web'),'tuning.js'),'utf8'),context);
const flush=async()=>{for(let i=0;i<5;i++)await new Promise(setImmediate);},click=id=>el(id).fire('click');
async function poll(){const [id,fn]=[...timers].at(-1);timers.delete(id);await fn();await flush();}
(async()=>{
 // A valid completed camera batch fills the choices immediately; a fresh preview
 // supplies fingerprints before saving. An intentionally injected batch is ignored.
 state.cameraBatches[3]={signature:JSON.stringify(state.cams[3]),defect:false,rows:[{frame:'f3',verdict:'REJECT',score:20,ms:40},{frame:'f2',verdict:'OK',score:0,ms:40}]};
 let releasePreview;holdPreview=new Promise(r=>releasePreview=r);const opening=context.window.TuningUI.open();await flush();
 assert.equal(el('tuningFrames').children[3].children[2].value,'bad','reuse existing camera inspection immediately');
 assert.equal(Object.keys(saved).length,0,'cached predictions wait for current image fingerprints');releasePreview();holdPreview=null;await opening;await flush();
 assert.equal(saved.f3.label,'good','fresh preview replaces only the uncommitted cached guess');
 assert.equal(el('tuningFrames').children.length,20,'20 frames per page');assert.equal(requests.find(r=>r.route.includes('/preview')).body.frames.length,20);
 assert.equal(Object.keys(saved).length,19,'complete inspection results populate and persist initial choices');assert.equal(saved.f1.label,'bad');assert.equal(saved.f1.source,'inspection');assert.equal(saved.f2,undefined,'incomplete inspection has no automatic truth label');
 assert.equal(el('tuningApply').disabled,true);assert.equal(el('tuningStart').disabled,true);
 const canvas=el('tuningCanvas');await el('tuningFrames').children[1].fire('click');
 await canvas.fire('pointerdown',{clientX:25,clientY:20,pointerId:1});await canvas.fire('pointerup',{clientX:45,clientY:40,pointerId:1});await flush();
 await click('tuningGoodPage');await flush();assert.equal(saved.f1.label,'bad','drawing a region confirms an automatic bad; bulk action preserves it');assert.equal(saved.f1.source,'manual');
 const correction=el('tuningFrames').children[1].children[2];correction.value='good';await correction.fire('change');await flush();await el('tuningFrames').children[0].fire('click');
 await click('tuningMarkBad');await flush();assert.equal(saved.f0.label,'bad');assert.equal(el('tuningStart').disabled,true,'bad requires region');
 await click('tuningGoodPage');await flush();assert.equal(Object.values(saved).filter(e=>e.label==='good').length,19,'bulk action preserves bad labels');
 await canvas.fire('pointerdown',{clientX:25,clientY:20,pointerId:1});await canvas.fire('pointerup',{clientX:45,clientY:40,pointerId:1});await flush();
 assert.deepEqual(saved.f0.regions,[[25,20,20,20]]);assert.equal(el('tuningStart').disabled,false);
 await click('tuningStart');await flush();assert.equal(requests.at(-1).body.max_mean_ms,80);assert.equal(el('tuningApply').disabled,true);
 const params={sensitivity:.85,shift_tolerance_x:5,comparison_color_threshold:12,min_blob_area:20,reject_threshold:10};
 job={...job,state:'ready',phase:'Готово',stale:false,baseline_params:params,proposed_params:params,max_mean_ms:80,
  baseline:{false_rejects:1,missed_defects:1,mean_ms:40},result:{feasible:true,false_rejects:0,missed_defects:0,incomplete:0,mean_ms:41,rows:[]}};
 await poll();assert.equal(el('tuningApply').disabled,false);assert.equal(requests.filter(r=>r.route.includes('/apply')).length,0,'candidate never auto applies');
 el('tuningView').value='after';await el('tuningView').fire('change');assert.equal(requests.at(-1).body.proposal_id,'j1','unlabelled frames also preview candidate');
 await click('tuningApply');await flush();assert.deepEqual(requests.find(r=>r.route.includes('/apply')).body,{id:'j1'});assert.equal(state.cams[3].reject_threshold,10);
 assert.equal(state.cams[4].reject_threshold,undefined);assert.equal(el('tuningApply').disabled,true);
 await click('tuningNext');await flush();assert.equal(el('tuningFrames').children.length,5);assert.equal(requests.filter(r=>r.route.includes('/preview')).at(-1).body.frames.length,5);
 assert.equal(saved.f20.source,'inspection','candidate preview never supplies the expected labels');
 // Reopened result can be used, but editing truth disables Apply immediately, before server acknowledges it.
 job={...job,state:'ready'};context.window.TuningUI.close();await context.window.TuningUI.open();await flush();assert.equal(el('tuningApply').disabled,false);
 assert.equal(el('tuningFrames').children[1].children[2].value,'good','manual correction wins over the detector REJECT on reopen');
 let release;holdLabels=new Promise(r=>release=r);void click('tuningMarkGood');await flush();assert.equal(el('tuningApply').disabled,true);
 await poll();assert.equal(el('tuningApply').disabled,true,'older ready response cannot authorize applying after local edits');
 context.window.TuningUI.cameraChanged(4);assert.equal(el('tuningDialog').hidden,true);release();holdLabels=null;await flush();assert.equal(el('tuningDialog').hidden,true,'late labels response cannot reopen another camera');
 delete saved.f10;state.cameraBatches[3]={signature:JSON.stringify(state.cams[3]),defect:true,rows:[{frame:'f10',verdict:'REJECT',score:100,ms:40}]};
 holdPreview=new Promise(r=>releasePreview=r);const injectedOpening=context.window.TuningUI.open();await flush();
 assert.equal(el('tuningFrames').children[10].children[2].value,'unknown','injected defects cannot seed real image labels');
 releasePreview();holdPreview=null;await injectedOpening;await flush();assert.equal(saved.f10.label,'good');context.window.TuningUI.close();
 console.log('Tuning UI: pages of 20, draft labels, source-pixel regions, candidate previews, explicit Apply and stale-response guards passed');
})().catch(e=>{console.error(e);process.exitCode=1;});
