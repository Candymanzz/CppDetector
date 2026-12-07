"use strict";
(() => {
  let context = null, generation = 0;
  const active = c => context === c && c.open;
  const node = (tag, text, cls) => {const e=document.createElement(tag);if(text!==undefined)e.textContent=text;if(cls)e.className=cls;return e;};
  const currentLabel = (c, frame) => c.labels[frame] || {label:"unknown",regions:[]};
  const pageFrames = c => c.frames.slice(c.page*20,c.page*20+20);
  const rowsFor = (c, view) => view === "after" ? c.job?.result?.rows || [] : c.job?.state==="applied" ? [] : c.job?.baseline?.rows || [];
  const observation = (c, frame) => $("tuningView").value==="after" ? c.proposedPreview.get(frame)||rowsFor(c,"after").find(r=>r.frame===frame)||c.preview.get(frame) : c.preview.get(frame)||rowsFor(c,"before").find(r=>r.frame===frame);
  const imageFingerprint = (c, frame) => observation(c,frame)?.image_fingerprint;
  function error(c,message) {if(!active(c))return;$("tuningError").textContent=message||"";$("tuningError").hidden=!message;}
  function close() {
    if(context){context.open=false;clearTimeout(context.pollTimer);}
    ++generation;$("tuningDialog").hidden=true;document.body.classList.remove("tuning-open");$("autoTune").focus?.();
  }
  function counts(c) {let good=0,bad=0,missing=0;for(const value of Object.values(c.labels)){if(value.label==="good")++good;if(value.label==="bad"){++bad;if(!value.regions.length)++missing;}}return {good,bad,missing};}
  function render(c) {
    if(!active(c))return;
    const n=counts(c),job=c.job||{state:"none"},running=job.state==="running";
    $("tuningPage").textContent=`${c.frames.length?c.page*20+1:0}–${Math.min(c.frames.length,(c.page+1)*20)} из ${c.frames.length}`;
    $("tuningPrev").disabled=c.page===0;$("tuningNext").disabled=(c.page+1)*20>=c.frames.length;
    $("tuningLabelCount").textContent=`Отмечено: годных ${n.good}, брак ${n.bad}`+(n.missing?` · без зоны ${n.missing}`:"");
    $("tuningStart").disabled=c.loading||c.seeded.size>0||c.busy||running||c.pending>0||c.dirty.size>0||!n.good||!n.bad||!!n.missing;
    $("tuningCancel").disabled=!running;
    $("tuningView").disabled=!["ready","conflict","applied"].includes(job.state);
    $("tuningApply").disabled=c.busy||job.state!=="ready"||!job.result?.feasible||job.stale||c.pending>0||c.dirty.size>0||c.jobLabelEpoch!==c.labelEpoch;
    $("tuningRetry").hidden=c.dirty.size===0||c.pending>0;
    $("tuningGoodPage").disabled=c.loading;$("tuningPreview").disabled=c.loading;
    let status=c.loading?"Проверяем текущие настройки на кадрах…":!n.good||!n.bad?"Отметьте хотя бы один годный кадр и один брак; на браке выделите дефект.":n.missing?"На отмеченных бракованных кадрах нужно обвести дефект.":"Разметка сохранена. Можно начать подбор.";
    if(c.pending)status="Сохраняем отметки…";
    if(job.state!=="none")status=job.phase+(running?` · вариант ${job.tested}/${job.max_trials}, кадр ${job.frame_done}/${job.frame_total}`:"");
    if(job.stale||c.jobLabelEpoch!==c.labelEpoch&&job.state!=="none")status+=" · Настройки или разметка изменились — повторите подбор.";
    $("tuningStatus").textContent=status;
    const list=$("tuningFrames"),listKey=JSON.stringify(pageFrames(c).map(frame=>[frame,c.selected,currentLabel(c,frame),observation(c,frame)]));
    if(c.listKey!==listKey){c.listKey=listKey;list.replaceChildren();
    for(const frame of pageFrames(c)) {
      const label=currentLabel(c,frame),r=observation(c,frame),row=node("div",undefined,"tuning-frame"+(frame===c.selected?" selected":""));
      const image=node("img");image.alt=frame;image.src=`/api/frame?cam=${c.camera}&frame=${encodeURIComponent(frame)}`;
      const details=node("div");details.append(node("b",frame));
      const stale=r&&label.image_fingerprint&&r.image_fingerprint!==label.image_fingerprint;
      const description=stale?"Кадр изменён — разметьте заново":r?`${r.verdict==="OK"?"ГОДЕН":r.verdict==="REJECT"?"БРАК":"Без контроля"} · ${fmt(r.score,2)} · ${fmt(r.ms,0)} мс`:"Проверка…";
      details.append(node("small",description,stale?"tuning-warning":""));
      if(label.label==="good"&&r?.verdict==="REJECT")details.append(node("small","Ложное срабатывание","tuning-warning"));
      if(label.label==="bad")details.append(node("small",label.regions.length?`Областей дефекта: ${label.regions.length}`:"Нужно обвести дефект","tuning-warning"));
      if(label.source==="inspection")details.append(node("small","Подставлено из проверки"));
      const select=node("select");select.setAttribute("aria-label",`Разметка ${frame}`);
      for(const [value,title] of [["unknown","Не отмечен"],["good","Годный"],["bad","Брак"]]){const option=node("option",title);option.value=value;select.append(option);}
      select.value=label.label;select.addEventListener("click",event=>event.stopPropagation());
      select.addEventListener("change",()=>mark(c,frame,select.value));
      row.addEventListener("click",()=>selectFrame(c,frame));row.append(image,details,select);list.append(row);
    }
    }
    $("tuningFrameName").textContent=c.selected||"Выберите кадр";
    $("tuningClearRegions").disabled=!c.selected||!currentLabel(c,c.selected).regions.length;
    $("tuningRegionInfo").textContent=c.selected&&currentLabel(c,c.selected).label==="bad"?"Обведите дефект мышью. Можно добавить несколько областей; каждая должна обнаруживаться.":"Красные рамки — найденные области. Жёлтые — ваша разметка. Для выделения выберите «Брак».";
    renderReport(c);draw(c);
  }
  function draw(c) {
    if(!active(c))return;const canvas=$("tuningCanvas"),ctx=canvas.getContext("2d");ctx.clearRect(0,0,canvas.width,canvas.height);
    if(!c.image)return;ctx.drawImage(c.image,0,0,canvas.width,canvas.height);const k=Math.max(1,canvas.width/700);
    ctx.lineWidth=2*k;ctx.strokeStyle="#ff3838";ctx.setLineDash([]);
    for(const box of observation(c,c.selected)?.zones||[])ctx.strokeRect(...box);
    ctx.strokeStyle="#ffd400";ctx.lineWidth=3*k;ctx.setLineDash([6*k,4*k]);
    for(const box of currentLabel(c,c.selected).regions)ctx.strokeRect(...box);
    if(c.drag){const [x,y]=c.drag.start,[xx,yy]=c.drag.end;ctx.strokeRect(Math.min(x,xx),Math.min(y,yy),Math.abs(xx-x),Math.abs(yy-y));}
    ctx.setLineDash([]);
  }
  function selectFrame(c,frame) {
    if(!active(c))return;c.selected=frame;c.image=null;c.drag=null;render(c);
    const image=new Image();image.onload=()=>{if(!active(c)||c.selected!==frame)return;c.image=image;$("tuningCanvas").width=image.naturalWidth;$("tuningCanvas").height=image.naturalHeight;draw(c);};
    image.src=`/api/frame?cam=${c.camera}&frame=${encodeURIComponent(frame)}&t=${Date.now()}`;
  }
  function seedInspectionLabels(c,rows,persist=true) {
    let changed=false;
    for(const row of rows) {
      if(!pageFrames(c).includes(row.frame)||c.labels[row.frame]&&!c.seeded.has(row.frame))continue;
      if(row.control_complete===false||!["OK","REJECT"].includes(row.verdict)){if(c.seeded.delete(row.frame))delete c.labels[row.frame];continue;}
      c.labels[row.frame]={label:row.verdict==="OK"?"good":"bad",regions:[],source:"inspection",...(row.image_fingerprint?{image_fingerprint:row.image_fingerprint}:{})};
      if(persist){c.seeded.delete(row.frame);c.revisions[row.frame]=(c.revisions[row.frame]||0)+1;c.labelEpoch++;c.dirty.add(row.frame);changed=true;}
      else c.seeded.add(row.frame);
    }
    if(changed)void queueLabels(c);
  }
  async function loadPage(c,selected) {
    if(!active(c))return;const page=c.page,request=++c.previewRequest;
    if(!pageFrames(c).length){c.loading=false;render(c);return;}
    c.loading=true;render(c);selectFrame(c,selected||pageFrames(c)[0]);
    try {
      const after=$("tuningView").value==="after"&&["ready","conflict","applied"].includes(c.job?.state);
      if(after&&pageFrames(c).some(frame=>!c.labels[frame])) {
        const baseline=await post(`/api/tuning/preview?cam=${c.camera}`,{reference_fingerprint:c.reference,frames:pageFrames(c)});
        if(!active(c)||request!==c.previewRequest)return;
        for(const row of baseline.rows)c.preview.set(row.frame,row);seedInspectionLabels(c,baseline.rows);
      }
      const response=await post(`/api/tuning/preview?cam=${c.camera}`,{reference_fingerprint:c.reference,frames:pageFrames(c),...(after?{proposal_id:c.job.id}:{})});
      if(!active(c)||request!==c.previewRequest)return;for(const row of response.rows)(after?c.proposedPreview:c.preview).set(row.frame,row);if(!after)seedInspectionLabels(c,response.rows);error(c,"");
    }catch(e){if(request===c.previewRequest)error(c,e.message);}finally{if(active(c)&&c.page===page&&request===c.previewRequest){c.loading=false;render(c);}}
  }
  function queueLabels(c) {
    const entries=[...c.dirty].map(frame=>({frame,...structuredClone(currentLabel(c,frame)),...(imageFingerprint(c,frame)?{image_fingerprint:imageFingerprint(c,frame)}:{})}));
    if(!entries.length)return c.saveQueue;
    const revisions=Object.fromEntries(entries.map(e=>[e.frame,c.revisions[e.frame]]));c.pending++;render(c);
    c.saveQueue=c.saveQueue.catch(()=>false).then(async()=>{
      try {
        await post(`/api/tuning/labels?cam=${c.camera}`,{reference_fingerprint:c.reference,labels:entries});
        for(const entry of entries)if(c.revisions[entry.frame]===revisions[entry.frame])c.dirty.delete(entry.frame);
        error(c,"");return true;
      }catch(e){error(c,e.message);return false;}finally{c.pending--;render(c);}
    });return c.saveQueue;
  }
  function changed(c,frame) {c.seeded.delete(frame);if(c.labels[frame])c.labels[frame].source="manual";c.revisions[frame]=(c.revisions[frame]||0)+1;c.labelEpoch++;c.dirty.add(frame);void queueLabels(c);}
  function mark(c,frame,label) {
    if(!active(c))return;
    const previous=currentLabel(c,frame),fresh=imageFingerprint(c,frame);
    const regions=label==="bad"&&previous.label==="bad"&&(!fresh||!previous.image_fingerprint||fresh===previous.image_fingerprint)?previous.regions:[];
    c.seeded.delete(frame);c.labels[frame]={label,regions,source:"manual",...(fresh?{image_fingerprint:fresh}:{})};changed(c,frame);selectFrame(c,frame);
  }
  function renderReport(c) {
    const box=$("tuningReport"),job=c.job,key=JSON.stringify([job?.baseline,job?.result,job?.proposed_params]);
    if(c.reportKey===key)return;c.reportKey=key;box.replaceChildren();if(!job?.result?.rows)return;
    const result=job.result,before=job.baseline;
    const summary=node("p",job.state==="running"?"Лучший проверенный вариант; подбор ещё идёт.":result.feasible?"Найден вариант, выполняющий все отметки.":"Подходящего варианта среди проверенных настроек нет.",result.feasible?"success":"conflict");box.append(summary);
    box.append(node("p",`Ложный брак: ${before?.false_rejects??"—"} → ${result.false_rejects}; пропущенные дефекты: ${before?.missed_defects??"—"} → ${result.missed_defects}; без контроля: ${result.incomplete}. Анализ: ${fmt(before?.mean_ms,1)} → ${fmt(result.mean_ms,1)} мс.`,"small"));
    if(result.mean_ms>job.max_mean_ms)box.append(node("p",`Время превышает лимит ${job.max_mean_ms} мс.` ,"conflict"));
    const table=node("table"),head=node("tr");for(const text of ["Параметр","Сейчас / до подбора","Предлагается"])head.append(node("th",text));table.append(head);
    const color=node("tr"),oldColor=!!job.baseline_params.comparison_color_enabled,newColor=!!job.proposed_params.comparison_color_enabled;
    color.append(node("td","Цветовой контроль"),node("td",oldColor?"Включён":"Выключен"),node("td",newColor?"Включён":"Выключен",oldColor!==newColor?"changed":""));table.append(color);
    for(const [key,title,precision] of [["sensitivity","Чувствительность",2],["shift_tolerance_x","Допуск сравнения X/Y, px",0],["comparison_color_threshold","Цветовой порог",1],["min_blob_area","Минимальная площадь, px",0],["reject_threshold","Порог брака",1]]) {
      const a=job.baseline_params[key],b=job.proposed_params[key],row=node("tr"),display=value=>key==="reject_threshold"?Number(value).toPrecision(5):fmt(value,precision);row.append(node("td",title),node("td",display(a)),node("td",display(b),a!==b?"changed":""));table.append(row);
    }
    box.append(table);const details=node("details"),title=node("summary","Результаты по кадрам и несовпадения");details.append(title);
    const rows=node("table");for(const r of result.rows){const tr=node("tr");tr.append(node("td",r.frame),node("td",fmt(r.score,3)),node("td",r.problem||"Условие выполнено",r.problem?"conflict":""));tr.style.cursor="pointer";tr.addEventListener("click",()=>{const index=c.frames.indexOf(r.frame);if(index>=0){c.page=Math.floor(index/20);$("tuningView").value="after";void loadPage(c,r.frame);}});rows.append(tr);}details.append(rows);box.append(details);
    if(!result.feasible)details.open=true;
  }
  async function poll(c,repeat=true) {
    if(!active(c))return;
    try {const job=await api(`/api/tuning/job?cam=${c.camera}`);if(!active(c))return;if(!repeat||!c.busy){c.job=job;if(job.state==="error")error(c,job.error);render(c);}}
    catch(e){error(c,e.message);}
    if(repeat&&active(c))c.pollTimer=setTimeout(()=>poll(c),1000);
  }
  async function open() {
    const camera=S.cam;if(!await saveParams(camera)||S.cam!==camera)return;
    close();const token=++generation;
    const c={camera,open:true,busy:false,page:0,previewRequest:0,frames:[],labels:{},seeded:new Set(),reference:"",selected:null,preview:new Map(),proposedPreview:new Map(),image:null,job:null,labelEpoch:0,jobLabelEpoch:0,revisions:{},dirty:new Set(),pending:0,saveQueue:Promise.resolve(true)};
    context=c;$("tuningView").value="before";$("tuningDialog").hidden=false;document.body.classList.add("tuning-open");$("tuningTitle").textContent=`Подбор настроек · камера ${camera}`;error(c,"");render(c);
    try {const data=await api(`/api/tuning?cam=${camera}`);if(!active(c)||token!==generation)return;c.reference=data.reference_fingerprint;c.frames=data.frames;c.labels=data.labels;
      const batch=S.cameraBatches?.[camera];if(batch?.signature===JSON.stringify(S.cams[camera])&&!batch.defect){for(const row of batch.rows)c.preview.set(row.frame,row);seedInspectionLabels(c,batch.rows,false);}
      await loadPage(c);if(active(c))void poll(c);}
    catch(e){error(c,e.message);}
  }
  $("autoTune").addEventListener("click",open);$("tuningClose").addEventListener("click",close);
  for(const [id,delta] of [["tuningPrev",-1],["tuningNext",1]])$(id).addEventListener("click",()=>{const c=context;if(!c)return;c.page+=delta;void loadPage(c);});
  $("tuningPreview").addEventListener("click",()=>context&&loadPage(context,context.selected));
  $("tuningGoodPage").addEventListener("click",()=>{const c=context;if(!c)return;for(const frame of pageFrames(c))if(currentLabel(c,frame).label==="unknown"||currentLabel(c,frame).source==="inspection"){c.seeded.delete(frame);c.labels[frame]={label:"good",regions:[],source:"manual",...(imageFingerprint(c,frame)?{image_fingerprint:imageFingerprint(c,frame)}:{})};c.revisions[frame]=(c.revisions[frame]||0)+1;c.dirty.add(frame);c.labelEpoch++;}void queueLabels(c);});
  $("tuningRetry").addEventListener("click",()=>context&&queueLabels(context));
  $("tuningMarkGood").addEventListener("click",()=>context?.selected&&mark(context,context.selected,"good"));
  $("tuningMarkBad").addEventListener("click",()=>context?.selected&&mark(context,context.selected,"bad"));
  $("tuningClearRegions").addEventListener("click",()=>{const c=context;if(!c?.selected)return;c.labels[c.selected]={...currentLabel(c,c.selected),regions:[]};changed(c,c.selected);});
  $("tuningView").addEventListener("change",()=>context&&loadPage(context,context.selected));
  $("tuningStart").addEventListener("click",async()=>{
    const c=context;if(!c||c.busy)return;c.busy=true;render(c);try {
      if(!await saveParams(c.camera)||!await c.saveQueue||c.dirty.size)throw new Error("Сначала сохраните отметки и параметры");
      const epoch=c.labelEpoch;error(c,"");$("tuningView").value="before";c.proposedPreview.clear();c.job=await post(`/api/tuning/start?cam=${c.camera}`,{reference_fingerprint:c.reference,max_mean_ms:Number($("tuningTimeLimit").value),max_trials:64});c.jobLabelEpoch=epoch;render(c);
    }catch(e){error(c,e.message);}finally{c.busy=false;render(c);}
  });
  $("tuningCancel").addEventListener("click",async()=>{const c=context;if(!c?.job?.id)return;try{c.job=await post(`/api/tuning/cancel?cam=${c.camera}`,{id:c.job.id});render(c);}catch(e){error(c,e.message);}});
  $("tuningApply").addEventListener("click",async()=>{
    const c=context;if(!c?.job?.id||c.busy)return;c.busy=true;render(c);
    try {if(!await saveParams(c.camera)||!await c.saveQueue||c.dirty.size)throw new Error("Сначала сохраните отметки и параметры");
      const result=await post(`/api/tuning/apply?cam=${c.camera}`,{id:c.job.id});Object.assign(S.cams[c.camera],result.params);S.cameraBatches[c.camera]=null;
      if(S.cam===c.camera)await reloadState();if(!active(c))return;await poll(c,false);await loadPage(c,c.selected);toast("Настройки подбора применены к камере "+c.camera);
    }catch(e){error(c,e.message);if(active(c))await poll(c,false);}finally{c.busy=false;render(c);}
  });
  const canvas=$("tuningCanvas");
  const point=event=>{const r=canvas.getBoundingClientRect();return [Math.max(0,Math.min(canvas.width-1,Math.round((event.clientX-r.left)*canvas.width/r.width))),Math.max(0,Math.min(canvas.height-1,Math.round((event.clientY-r.top)*canvas.height/r.height)))];};
  canvas.addEventListener("pointerdown",event=>{const c=context;if(!c?.image||currentLabel(c,c.selected).label!=="bad")return;const start=point(event);c.drag={start,end:start};canvas.setPointerCapture(event.pointerId);draw(c);});
  canvas.addEventListener("pointermove",event=>{if(context?.drag){context.drag.end=point(event);draw(context);}});
  canvas.addEventListener("pointerup",event=>{const c=context;if(!c?.drag)return;c.drag.end=point(event);const {start:[x,y],end:[xx,yy]}=c.drag;c.drag=null;
    const box=[Math.min(x,xx),Math.min(y,yy),Math.abs(xx-x),Math.abs(yy-y)];if(box[2]>=2&&box[3]>=2){const label=currentLabel(c,c.selected);if(label.regions.length<16){label.regions.push(box);changed(c,c.selected);}}render(c);
  });
  canvas.addEventListener("pointercancel",()=>{if(context){context.drag=null;draw(context);}});
  window.addEventListener("keydown",event=>{if(!context?.open)return;if(event.key==="Escape"){event.preventDefault();event.stopImmediatePropagation();close();}if((event.ctrlKey||event.metaKey)&&event.key==="Enter"){event.preventDefault();event.stopImmediatePropagation();}},true);
  window.TuningUI={open,close,cameraChanged(camera){if(context?.open&&context.camera!==camera)close();}};
})();
