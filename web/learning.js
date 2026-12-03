"use strict";
function cancelLearning() {
  S.learning = false; S.learnBox = null;
  if (typeof draw === "function") draw();
}
function comparisonBypassesLearning(c=cur()) {
  return !!(c?.comparison_paired_enabled||(c?.comparison_color_enabled&&!c?.geometric_learning_enabled));
}
function canLearnFrame(r) {
  return r && !comparisonBypassesLearning() && !r.comparison?.learning_bypassed && ((!cur()?.adaptive_roi_enabled && !r.adaptive_roi?.enabled) || (cur()?.geometric_learning_enabled && r.geometric_learning_available)) && r.control_complete !== false && r.cam === S.cam && r.ver && !r.defect_injected && r.verdict !== "NO_REFERENCE" && r.learning_bbox;
}
function updateLearningAction(resetInfo = false) {
  const r = S.learningResult, saved = r && S.learnedResult === r;
  $("learnFrame").disabled = !!S.learningSaving || !canLearnFrame(r) || saved;
  $("learnFrame").textContent = S.learningSaving ? "Добавление…" : saved ? "Добавлено в анализ" : "Дообучить";
  if(comparisonBypassesLearning()||r?.comparison?.learning_bypassed) {
    $("learnInfo").textContent="Изолированное сравнение: допэталоны и дообучение временно не применяются.";return;
  }
  if (!S.learningSaving && !saved && (resetInfo || !canLearnFrame(r))) $("learnInfo").textContent = !r
    ? "Сначала проверьте кадр."
    : (r.adaptive_roi?.enabled || cur()?.adaptive_roi_enabled) && !cur()?.geometric_learning_enabled ? "В адаптивном режиме дообучение недоступно."
    : r.defect_injected ? "Тестовый дефект нельзя сохранять как норму."
    : !r.learning_bbox ? "На карте нет аномалий для дообучения."
    : "Участок будет выбран автоматически по карте аномалий с запасом 10 px.";
  if(cur()?.comparison_color_enabled&&cur()?.geometric_learning_enabled&&canLearnFrame(r)&&!saved)
    $("learnInfo").textContent="Допэталон обучает яркостные отличия. Цветовые отличия сохраняются независимо от дообучения.";
}
async function refreshLearned() {
  const cam = S.cam;
  try {
    const data = await api("/api/learning?cam=" + cam);
    if (S.cam !== cam) return;
    const box = $("learnedCases"); box.replaceChildren();
    for (const item of data.cases) {
      const row = el("div", "row");
      const img = el("img"); img.width = 80; img.alt = "Образец нормы";
      img.src = "/api/learning/image?cam=" + cam + "&id=" + encodeURIComponent(item.id);
      const del = el("button", "", "Удалить");
      del.onclick = async () => {
        try { await api("/api/learning?cam=" + cam + "&id=" + encodeURIComponent(item.id), {method:"DELETE"}); await refreshLearned(); }
        catch(e) { /* api displays error */ }
      };
      const b=item.scope_bbox||item.bbox;
      row.append(img,el("span","small",(item.active ? "Активен" : "Другой эталон") + " · " + [b.x,b.y,b.width,b.height].join(", ")),del);
      box.append(row);
    }
    if(!data.cases.length) box.append(el("p","muted small","Образцов пока нет"));
  } catch(e) { /* api displays error */ }
}

$("learnRefresh").onclick = refreshLearned;
$("learnFrame").onclick = async () => {
  const r = S.learningResult, cam = S.cam;
  if (S.learningSaving || !canLearnFrame(r) || S.learnedResult === r) return;
  S.learningSaving = true;
  updateLearningAction();
  try {
    // Pin the inspected frame before preview/save; the server also checks its version.
    await api("/api/run?on=0", {method:"POST"});
    const image = await new Promise((resolve, reject) => {
      const img = new Image();
      img.onload = () => resolve(img);
      img.onerror = () => reject(new Error("Кадр изменился. Проверьте его повторно."));
      img.src = "/api/inspected?cam=" + cam + "&version=" + r.ver;
    });
    if (S.cam !== cam || S.learningResult !== r) throw new Error("Кадр изменился. Проверьте его повторно.");
    setMode("result");
    S.learning = true; S.learningImage = image; S.learnBox = r.learning_bbox;
    draw();
    const saved = await post("/api/learning?cam=" + cam, {version:r.ver});
    if(saved.features?.ready === false) throw new Error("Образец сохранён, но признаки не подготовлены: " + saved.features.error);
    if(saved.accepted_cases?.[0]?.display_bbox||saved.accepted_cases?.[0]?.bbox) {S.learnBox=saved.accepted_cases[0].display_bbox||saved.accepted_cases[0].bbox;draw();}
    if (S.cam === cam && S.learningResult === r) {
      S.learnedResult = r;
      $("learnInfo").textContent = "Выделенный участок сохранён как норма. Повторите проверку кадра.";
      await refreshLearned();
    }
    toast("Образец сохранён. Повторите проверку кадра для новой оценки");
  } catch(e) {
    if (S.cam === cam && S.learningResult === r) {
      cancelLearning();
      $("learnInfo").textContent = e.message;
    }
    toast(e.message, true);
  } finally {
    S.learningSaving = false;
    updateLearningAction();
  }
};

for (const [id,key] of [["learningRobust","learning_robust_enabled"],["learningShadows","learning_shadow_enabled"],["featureLearningEnabled","feature_learning_enabled"],["photometricEnabled","photometric_enabled"]]) {
  $(id).addEventListener("change",async()=>{
    const cam=S.cam,value=$(id).checked;
    try {await post("/api/camera?cam="+cam,{[key]:value});if(S.cam===cam){cur()[key]=value;if(key==="feature_learning_enabled"&&value){cur().comparison_paired_enabled=false;$("comparisonPaired").checked=false;cur().comparison_color_enabled=false;$("comparisonColor").checked=false;cur().geometric_learning_enabled=false;$("geometricLearningEnabled").checked=false;}$("learningRobust").disabled=!!(cur().feature_learning_enabled||cur().geometric_learning_enabled||cur().comparison_paired_enabled||cur().comparison_color_enabled);$("learningShadows").disabled=$("learningRobust").disabled;S.learningResult=null;S.learnedResult=null;updateLearningAction(true);await refreshLearned();}cancelLearning();toast("Настройка сохранена. Повторите проверку кадра");}
    catch(e){if(S.cam===cam)$(id).checked=!!cur()[key];}
  });
}
function renderLearningDiagnostics(box,r) {
  if(r.comparison?.enabled) {
    const c=r.comparison,details=el("details");
    details.append(el("summary","small","Ослабление сравнения · "+fmt(c.ms,2)+" мс"));
    if(c.comparison_color_enabled)details.append(el("p","small","Изменение цвета: "+(c.color_pixels||0)+" пикселей; порог "+fmt(c.comparison_color_threshold,0)+"; "+fmt(c.color_ms,2)+" мс."));
    if(c.color_geometric_learning)details.append(el("p","small","Геометрические допэталоны применяются к яркости; цвет сохраняется после дообучения."));
    details.append(el("p","small","До: "+(c.strict_changed_pixels||0)+"; после: "+(c.final_changed_pixels||0)+"; убрано: "+(c.suppressed_pixels||0)+" пикселей. Подтверждённых участков: "+(c.matched_cells||0)+"; превышений бюджета: "+(c.budget_cells||0)+". Карты до применения образцов нормы."));
    if(c.status==="budget_exceeded")details.append(el("p","small","Бюджет превышен: ослабление участка отменено, проверка неполная."));
    if(c.error)details.append(el("p","small",c.error));
    const names=["Строгое отличие","После ослабления","Убранные пиксели"];
    for(const map of c.maps||[]) {
      const figure=el("figure"),img=el("img");img.src=map.url;img.alt=names[map.kind];img.style.maxWidth="100%";
      figure.append(el("figcaption","small",names[map.kind]),img);details.append(figure);
    }
    box.append(details);
  }
  if(r.pose_check?.enabled) {
    const p=r.pose_check;
    box.append(el("p","small",p.evaluated?(p.reject?"Положение вне допуска изделия; изображение совмещено для сравнения.":"Положение в допуске изделия."):"Недостаточно данных для достоверной оценки положения."));
  }
  if(r.photometric?.enabled) {
    const d=r.photometric,details=el("details");
    details.append(el("summary","small","Компенсация освещения · "+fmt(d.ms,2)+" мс"));
    const statuses={applied:"Применена",no_change:"Поправка не потребовалась",insufficient_support:"Недостаточно данных; сохранено исходное сравнение",positioning_failed:"Смещение вне допуска; поправка не применена",error:"Ошибка; сохранено исходное сравнение"};
    details.append(el("p","small",(statuses[d.status]||d.status)+"; средняя поправка: "+fmt(d.mean_abs_correction,2)+"; максимальная: "+fmt(d.max_abs_correction,1)+"; среднее отличие: "+fmt(d.mean_error_before,2)+" → "+fmt(d.mean_error_after,2)));
    if(d.error)details.append(el("p","small",d.error));box.append(details);
  }
  if(r.comparison?.learning_bypassed) {
    box.append(el("p","muted small","Образцы нормы временно не применяются: включено изолированное сравнение."));return;
  }
  if(r.geometric_learning_enabled) {
    const details=el("details"),summary=el("summary","small","Геометрические допэталоны · "+fmt(r.learning_ms,1)+" мс");
    details.append(summary);
    for(const d of r.learning_diagnostics||[])details.append(el("p","small",(d.id||"Образцы")+": "+d.status+"; убрано пикселей: "+(d.removed_pixels||0)));
    box.append(details);return;
  }
  if(r.adaptive_roi?.enabled) {box.append(el("p","muted small","Образцы нормы в адаптивном режиме не применяются."));return;}
  if(r.feature_learning_enabled) {
    const details=el("details"),summary=el("summary","small","MobileNetV2 · "+fmt(r.learning_ms,1)+" мс");
    details.append(summary);
    const statuses={no_samples:"Нет образцов этого режима. Подтвердите годные варианты.",no_complete_tiles:"Нет полных участков с окружением; используется основное сравнение.",no_anomaly:"В обученных участках нет аномалий.",matched:"Применены образцы нормы.",no_effect:"Норма не подтвердилась; исходные отличия сохранены.",feature_error:"Признаки недоступны; используется основное сравнение."};
    for(const d of r.learning_diagnostics||[]) {
      details.append(el("p","small",statuses[d.status]||d.status));
      if(d.error)details.append(el("p","small",d.error));
      details.append(el("p","small","Участков в банке: "+(d.bank_tiles||0)+"; проверено: "+(d.tiles_checked||0)+"; сверх лимита: "+(d.tiles_deferred||0)+"; принято ячеек: "+(d.accepted_cells||0)+"; сохранено из-за деталей: "+(d.detail_blocked_cells||0)+"; убрано пикселей: "+(d.removed_pixels||0)));
    }
    box.append(details);return;
  }
  if(!r.learning_robust_enabled) {
    box.append(el("p","muted small","Образцы: прежнее сопоставление, устойчивый режим выключен"));return;
  }
  const details=el("details"),summary=el("summary","small","Применение образцов нормы · "+fmt(r.learning_ms,1)+" мс");
  details.append(summary);
  const statuses={matched:"применён",no_effect:"не уменьшил отличие",outside_region:"за пределами области проверки",no_anomaly:"нет аномалий рядом",crop_too_small:"слишком маленький участок",no_learned_difference:"образец почти не отличается от эталона"};
  const reasons={unreliable_match:"тень не сопоставлена уверенно",not_smooth:"изменение не похоже на плавную тень",lighting_change_too_large:"слишком сильно изменилась яркость"};
  const methods={shadow:"плавная тень",pattern:"изображение",pattern_and_shadow:"изображение + тень",none:"—"};
  for(const d of r.learning_diagnostics||[]) {
    const text=d.id+": "+(statuses[d.status]||d.status)+"; способ: "+(methods[d.method]||d.method)+
      "; убрано рабочих пикселей: "+d.removed_pixels+"; сдвиг: "+(d.shift||[]).map(v=>fmt(v,1)).join(", ")+" px"+
      "; сходство изображения: "+fmt(d.pattern_correlation,2)+"; тени: "+fmt(d.shadow_correlation,2)+
      (d.shadow_skip_reason?"; "+(reasons[d.shadow_skip_reason]||d.shadow_skip_reason):"");
    details.append(el("p","small",text));
  }
  if(!(r.learning_diagnostics||[]).length)details.append(el("p","muted small","Для текущего эталона нет активных образцов"));
  box.append(details);
}
