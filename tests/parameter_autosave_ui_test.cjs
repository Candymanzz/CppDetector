'use strict';
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm'),assert=require('node:assert/strict');
const web=path.resolve(process.argv[2]||path.join(__dirname,'../web'));
const elements=new Map(),requests=[],timers=new Map();let timerId=0,hold=null,fail=false;
function element(){return {value:'',textContent:'',style:{},dataset:{},children:[],listeners:{},classList:{toggle(){},contains(){return false;}},
 addEventListener(type,fn){(this.listeners[type]??=[]).push(fn);},append(...items){this.children.push(...items);},replaceChildren(...items){this.children=items;},replaceChild(){},
 querySelector(){return element();},getContext(){return new Proxy({},{get:()=>()=>{}});},getBoundingClientRect(){return {left:0,top:0,width:384,height:320};},setPointerCapture(){}};}
const document={getElementById(id){if(!elements.has(id))elements.set(id,element());return elements.get(id);},querySelectorAll(){return [];},createElement:element,createTextNode:t=>t,documentElement:element()};
const camera={frames:['reference','next'],reference:'reference',width:384,height:320,roi:[],seam:{enabled:false,pts:[],skip:[]},sensitivity:.85,reject_threshold:21,
 shift_tolerance_x:3,shift_tolerance_y:3,comparison_color_threshold:8,learning_search_radius:24,downscale:1,min_blob_area:20};
const state={inspection_engine:'cpp-detector-eefefce4',engine_source_commit:'eefefce455ea93a2184c8d4e9178a0f1eb45847a',cameras_info:Array.from({length:10},()=>structuredClone(camera))};
const context=vm.createContext({document,console,window:{addEventListener(){}},location:{hash:''},
 setTimeout(fn,delay){const id=++timerId;timers.set(id,{fn,delay});return id;},clearTimeout(id){timers.delete(id);},setInterval(){return ++timerId;},
 getComputedStyle(){return {getPropertyValue(){return '';}};},Image:class{constructor(){this.naturalWidth=384;this.naturalHeight=320;}set src(value){this.onload?.();}},
 async fetch(route,opts){requests.push({route,body:opts?.body?JSON.parse(opts.body):null});let ok=true,data;
  if(route.startsWith('/api/camera?')){
   const gate=hold;if(gate)await gate;
   if(fail){fail=false;ok=false;data={error:'settings fixture failure'};}
   else {const camera=state.cameras_info[Number(new URL(route,'http://fixture').searchParams.get('cam'))],patch=JSON.parse(opts.body);Object.assign(camera,{...patch,...(patch.seam?{seam:{...camera.seam,...patch.seam}}:{})});data={ok:true};}
  } else data=route==='/api/state'?state:route.startsWith('/api/status')?{last:[],running:false,period_ms:1000,batch:0,budget_ms:500}:route.startsWith('/api/inspect_all')?[]:route.startsWith('/api/inspect?')?{cam:3,ver:1,frame:'next',score:0,threshold:25,verdict:'OK',zones:[]}:route==='/api/testfiles'?[]:{cases:[]};
  return {ok,status:ok?200:400,async json(){return structuredClone(data);}};
 }});
const read=code=>vm.runInContext(code,context),el=id=>document.getElementById(id),flush=async()=>{for(let i=0;i<4;i++)await new Promise(setImmediate);};
const input=(key,value)=>{el(key).value=String(value);el(key).listeners.input[0]();};
const posts=()=>requests.filter(r=>r.route.startsWith('/api/camera?'));
const watchdog=setTimeout(()=>{console.error('Autosave test stalled');process.exit(1);},5000);
(async()=>{
 for(const file of ['app.js','learning.js'])read(fs.readFileSync(path.join(web,file),'utf8'));await flush();read('selectCam(3)');
 // The server was tuned while this browser retained the older whole form.
 Object.assign(state.cameras_info[3],{shift_tolerance_x:5,shift_tolerance_y:5,comparison_color_threshold:12});
 input('reject_threshold',25);await read('saveParams(3)');
 assert.deepEqual(posts().at(-1),{route:'/api/camera?cam=3',body:{reject_threshold:25}});
 assert.equal(state.cameras_info[3].shift_tolerance_x,5);assert.equal(state.cameras_info[3].shift_tolerance_y,5);assert.equal(state.cameras_info[3].comparison_color_threshold,12);
 // A timer belongs to the camera edited, even after switching before it fires.
 input('sensitivity',.8);const timer=[...timers.values()].find(t=>t.delay===300);assert.ok(timer);read('selectCam(4)');await timer.fn();
 assert.deepEqual(posts().at(-1),{route:'/api/camera?cam=3',body:{sensitivity:.8}});assert.equal(state.cameras_info[4].sensitivity,.85);assert.equal(read('S.cams[4].sensitivity'),.85);
 // Coalescing contains only intentionally edited fields; the shared slider writes X/Y together.
 input('shift_tolerance_x',6);input('comparison_color_threshold',11);await read('saveParams(4)');
 assert.deepEqual(posts().at(-1).body,{shift_tolerance_x:6,shift_tolerance_y:6,comparison_color_threshold:11});
 // Two overlapping saves are serialized; a late first response cannot replace a newer draft.
 read('selectCam(3)');let release;hold=new Promise(r=>release=r);input('reject_threshold',15);const first=read('saveParams(3)');await flush();
 const before=posts().length;input('reject_threshold',25);const second=read('saveParams(3)');await flush();assert.equal(posts().length,before);
 read('selectCam(4);selectCam(3)');assert.equal(Number(el('reject_threshold').value),25,'queued value survives camera switch');
 hold=null;release();await first;await second;assert.equal(state.cameras_info[3].reject_threshold,25);assert.equal(read('S.cams[3].reject_threshold'),25);
 // An inspection flushes the debounce and waits for persistence, not old settings.
 input('reject_threshold',24);const start=requests.length;await read('inspectCameraFrames()');
 assert.equal(requests[start].route,'/api/camera?cam=3');assert.ok(requests.slice(start+1).some(r=>r.route.startsWith('/api/inspect_all?cam=3')));assert.equal(state.cameras_info[3].reject_threshold,24);
 // Failure neither changes accepted settings nor permits inspection; the draft can retry.
 input('reject_threshold',25);fail=true;const inspectCount=()=>requests.filter(r=>r.route.startsWith('/api/inspect')).length,n=inspectCount();await read('inspectCameraFrames()');
 assert.equal(inspectCount(),n);assert.equal(state.cameras_info[3].reject_threshold,24);assert.equal(el('saveState').textContent,'не сохранено');
 await read('saveParams(3)');assert.equal(state.cameras_info[3].reject_threshold,25);
 assert.equal(state.cameras_info[3].shift_tolerance_x,5);assert.equal(state.cameras_info[3].comparison_color_threshold,12);
 const resetStart=posts().length;input('sensitivity',.7);await el('resetDetector').listeners.click[0]();
 assert.equal(state.cameras_info[3].sensitivity,.5);assert.ok(posts().slice(resetStart).every(r=>r.body.sensitivity!==.7),'explicit reset discards the old debounce');
 assert.equal([...timers.values()].filter(t=>t.delay===300).length,0);
 console.log('Parameter autosave UI passed: stale form, partial patch, captured camera/debounce, shared X/Y, coalescing, in-flight ordering, inspection flush, failure/retry and reset');
})().catch(error=>{console.error(error);process.exitCode=1;}).finally(()=>clearTimeout(watchdog));
