'use strict';
const fs=require('fs'),path=require('path'),vm=require('vm'),assert=require('assert/strict');
const web=path.resolve(process.argv[2]||path.join(__dirname,'../web')),elements=new Map(),requests=[];
function element(){return {value:'',textContent:'',style:{},dataset:{},width:640,height:480,children:[],listeners:{},classList:{toggle(){},contains(){return false;}},
 addEventListener(type,fn){(this.listeners[type]??=[]).push(fn);},append(...v){this.children.push(...v);},replaceChildren(...v){this.children=v;},replaceChild(){},
 querySelector(){return element();},getContext(){return new Proxy({},{get:()=>()=>{}});},getBoundingClientRect(){return {left:0,top:0,width:640,height:480};},setPointerCapture(){}};}
const document={getElementById(id){if(!elements.has(id))elements.set(id,element());return elements.get(id);},querySelectorAll(){return [];},createElement:element,createTextNode:t=>t,documentElement:element()};
const camera={frames:['first','next'],reference:'first',width:640,height:480,roi:[],seam:{enabled:false,pts:[],skip:[]},adaptive_roi_enabled:false,adaptive_roi_max_motion:96,adaptive_roi_min_coverage:.7};
const state={inspection_engine:'cpp-detector-eefefce4',engine_source_commit:'eefefce455ea93a2184c8d4e9178a0f1eb45847a',cameras_info:Array.from({length:10},()=>structuredClone(camera))};
let fail=false;
const context=vm.createContext({document,console,window:{addEventListener(){}},location:{hash:''},setTimeout(){return 1;},clearTimeout(){},setInterval(){return 1;},getComputedStyle(){return {getPropertyValue(){return '';}};},
 Image:class{constructor(){this.naturalWidth=640;this.naturalHeight=480;}set src(s){this.onload?.();}},
 async fetch(route,opts){requests.push({route,opts});const failed=fail&&route==='/api/camera?cam=0';
  if(!failed&&route==='/api/camera?cam=0'&&opts?.body){const body=JSON.parse(opts.body);if(Object.hasOwn(body,'comparison_paired_enabled')||Object.hasOwn(body,'comparison_color_enabled')){Object.assign(state.cameras_info[0],body);if(body.comparison_paired_enabled)state.cameras_info[0].geometric_learning_enabled=false;if(body.comparison_paired_enabled||body.comparison_color_enabled)state.cameras_info[0].feature_learning_enabled=false;}}
  const data=route==='/api/state'?state:route==='/api/testfiles'?[]:route.startsWith('/api/status')?{last:[],running:false,period_ms:1000,batch:0,budget_ms:500}:{cases:[],error:'failed'};return {ok:!failed,status:failed?400:200,async json(){return data;}};}});
(async()=>{
 for(const file of ['app.js','learning.js'])vm.runInContext(fs.readFileSync(path.join(web,file),'utf8'),context);
 for(let i=0;i<4;i++)await new Promise(setImmediate);
 const e=id=>document.getElementById(id);
 assert.equal(e('adaptiveRoiEnabled').checked,false);e('adaptiveRoiEnabled').checked=true;await e('adaptiveRoiEnabled').listeners.change[0]();
 assert.deepEqual(JSON.parse(requests.at(-1).opts.body),{adaptive_roi_enabled:true});
 vm.runInContext('selectCam(1)',context);assert.equal(e('adaptiveRoiEnabled').checked,false);
 vm.runInContext('selectCam(0)',context);assert.equal(e('adaptiveRoiEnabled').checked,true);
 fail=true;e('adaptiveRoiEnabled').checked=false;await e('adaptiveRoiEnabled').listeners.change[0]();fail=false;
 assert.equal(e('adaptiveRoiEnabled').checked,true,'failed save restores checkbox');
 vm.runInContext('renderResult({cam:0,ver:1,frame:"next",score:0,threshold:60,sensitivity:.5,verdict:"NOT_INSPECTED",reject:true,control_complete:false,reason:"adaptive_low_coverage",adaptive_roi:{enabled:true,coverage:.6,min_coverage:.7,inliers:20,features:100,residual_px:.5,ms:4},zones:[],learning_bbox:{x:10,y:10,width:20,height:20}})',context);
 assert.equal(e('learnFrame').disabled,true,'adaptive results cannot be learned');
 const texts=node=>[String(node?.textContent||''),...(node?.children||[]).flatMap(texts)];
 assert.ok(texts(e('result')).some(t=>t.includes('Контроль не выполнен')));
 assert.ok(texts(e('result')).some(t=>t.includes('60.0%')),'coverage is visible');
 e('geometricLearningEnabled').checked=true;await e('geometricLearningEnabled').listeners.change[0]();
 const modeRequest=requests.filter(r=>r.route==='/api/camera?cam=0').at(-1);
 assert.deepEqual(JSON.parse(modeRequest.opts.body),{geometric_learning_enabled:true,adaptive_roi_enabled:true});
 assert.equal(e('adaptiveRoiEnabled').checked,true);assert.equal(e('featureLearningEnabled').checked,false);
 assert.equal(vm.runInContext('!!canLearnFrame({cam:0,ver:2,control_complete:true,geometric_learning_available:true,adaptive_roi:{enabled:true},learning_bbox:{x:10,y:10,width:20,height:20}})',context),true,'complete canonical learning is enabled');
 assert.equal(vm.runInContext('!!canLearnFrame({cam:0,ver:2,control_complete:false,geometric_learning_available:true,adaptive_roi:{enabled:true},learning_bbox:{x:10,y:10,width:20,height:20}})',context),false,'incomplete canonical learning stays blocked');
 const html=fs.readFileSync(path.join(web,'index.html'),'utf8');assert.ok(html.includes('id="geometricLearningEnabled"'));
 e('comparisonPaired').checked=true;await e('comparisonPaired').listeners.change[0]();
 assert.deepEqual(JSON.parse(requests.filter(r=>r.route==='/api/camera?cam=0').at(-1).opts.body),{comparison_paired_enabled:true});
 assert.equal(e('comparisonPaired').checked,true);assert.equal(e('geometricLearningEnabled').checked,false);
 assert.equal(e('learnFrame').disabled,true,'sample learning is bypassed in the comparison experiment');
 vm.runInContext('selectCam(1)',context);assert.equal(e('comparisonPaired').checked,false);
 vm.runInContext('selectCam(0)',context);assert.equal(e('comparisonPaired').checked,true);
 fail=true;e('comparisonPaired').checked=false;await e('comparisonPaired').listeners.change[0]();fail=false;
 assert.equal(e('comparisonPaired').checked,true,'comparison mode rolls back after failed save');
 for(const id of ['comparisonRoiGuard','comparisonPaired','comparisonBudget','comparisonDiagnostics','poseIndependent'])assert.ok(html.includes('id="'+id+'"'));
 assert.ok(html.includes('id="comparisonColor"'));e('comparisonColor').checked=true;await e('comparisonColor').listeners.change[0]();
 assert.equal(e('comparisonColor').checked,true);assert.equal(e('learningRobust').disabled,true);
 vm.runInContext('selectCam(1)',context);assert.equal(e('comparisonColor').checked,false);
 vm.runInContext('selectCam(0)',context);assert.equal(e('comparisonColor').checked,true);
 fail=true;e('comparisonColor').checked=false;await e('comparisonColor').listeners.change[0]();fail=false;assert.equal(e('comparisonColor').checked,true);
 e('comparisonPaired').checked=false;await e('comparisonPaired').listeners.change[0]();
 e('geometricLearningEnabled').checked=true;await e('geometricLearningEnabled').listeners.change[0]();
 assert.equal(e('comparisonColor').checked,true,'geometric mode preserves colour');assert.equal(e('comparisonPaired').checked,false);
 assert.equal(vm.runInContext('!!canLearnFrame({cam:0,ver:2,control_complete:true,geometric_learning_available:true,comparison:{learning_bypassed:false},adaptive_roi:{enabled:true},learning_bbox:{x:10,y:10,width:20,height:20}})',context),true,'combined mode permits geometric learning');
 e('comparisonColor').checked=false;await e('comparisonColor').listeners.change[0]();e('comparisonColor').checked=true;await e('comparisonColor').listeners.change[0]();
 assert.equal(e('geometricLearningEnabled').checked,true,'colour toggle preserves geometric mode');
 vm.runInContext('selectCam(1)',context);assert.equal(e('comparisonColor').checked,false);assert.equal(e('geometricLearningEnabled').checked,false);
 vm.runInContext('selectCam(0)',context);assert.equal(e('comparisonColor').checked,true);assert.equal(e('geometricLearningEnabled').checked,true);
 console.log('Adaptive ROI UI: toggle, camera isolation, failure rollback, incomplete verdict, coverage and learning guard passed (mock DOM)');
})().catch(error=>{console.error(error);process.exitCode=1;});
