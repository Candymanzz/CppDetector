#include "app.h"
#include <opencv2/imgcodecs.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <set>
#include <stdexcept>

namespace cd {
namespace {
std::string fingerprint(const cv::Mat& image){return cas::Reference(image).fingerprint();}
json emptyLabels(const std::string& reference){return {{"schema_version",1},{"reference_fingerprint",reference},{"labels",json::object()}};}
void writeLabels(const fs::path& path,const json& labels) {
    fs::create_directories(path.parent_path());const auto temporary=fs::path(path.string()+".tmp");
    {std::ofstream stream(temporary);stream<<labels.dump(2);if(!stream)throw std::runtime_error("Не удалось записать разметку");}
    // Keep an old copy if replacement fails; never discard the annotation history first.
    const auto backup=fs::path(path.string()+".previous");
    if(fs::exists(path))fs::copy_file(path,backup,fs::copy_options::overwrite_existing);
    fs::copy_file(temporary,path,fs::copy_options::overwrite_existing);fs::remove(temporary);
}
bool listed(const std::vector<std::string>& frames,const std::string& name){return std::find(frames.begin(),frames.end(),name)!=frames.end();}
void requireReference(const json& body,const std::string& reference) {
    if(!body.is_object()||body.value("reference_fingerprint",std::string{})!=reference)
        throw std::runtime_error("Эталон изменился. Обновите список кадров.");
}
}
fs::path App::tuningLabelPath(int cam,const std::string& reference) const {
    return cfgPath_.parent_path()/(cfgPath_.stem().string()+"_tuning")/("camera-"+std::to_string(cam)+"-"+reference+".json");
}
json App::readTuningLabels(int cam,const std::string& reference) const {
    std::ifstream stream(tuningLabelPath(cam,reference));if(!stream)return emptyLabels(reference);
    auto doc=json::parse(stream,nullptr,false);
    if(doc.is_discarded()||!doc.is_object()||!doc.contains("labels")||!doc["labels"].is_object()||doc.value("reference_fingerprint",std::string{})!=reference)
        throw std::runtime_error("Не удалось прочитать файл разметки");
    return doc;
}
TuningSnapshot App::tuningSnapshot(int cam) {
    if(!validCam(cam))throw std::runtime_error("Неизвестная камера");
    auto& c=*cams_[cam];std::lock_guard<std::mutex> lock(c.m);
    if(c.ref.empty())throw std::runtime_error("У камеры нет эталона");
    for(const auto& p:c.roi)if(p.x<0||p.y<0||p.x>=c.ref.cols||p.y>=c.ref.rows)
        throw std::runtime_error("ROI выходит за изображение. Исправьте его перед подбором.");
    TuningSnapshot snapshot;snapshot.camera=cam;snapshot.revision=c.tuningRevision;snapshot.reference=c.ref.clone();
    snapshot.referenceFingerprint=fingerprint(c.ref);snapshot.params=c.p;snapshot.roi=c.roi;snapshot.seam=c.seam;
    if(const auto ref=learning_.reference(c.product))snapshot.learned=ref->learned();
    if(c.p.geometricLearningEnabled)snapshot.geometric=geometricStore().active(c.product);
    if(c.p.featureLearning.enabled)if(const auto ref=featureStore().reference(c.product))snapshot.features=ref->learned();
    return snapshot;
}
json App::tuningState(int cam,std::string& error) {
    try {
        if(!validCam(cam))throw std::runtime_error("Неизвестная камера");
        auto& c=*cams_[cam];std::string reference;std::vector<std::string> frames;std::string refName;
        {std::lock_guard<std::mutex> lock(c.m);if(c.ref.empty())throw std::runtime_error("Нет эталона");reference=fingerprint(c.ref);frames=c.frames;refName=c.refName;}
        std::lock_guard<std::mutex> labelsLock(tuningLabelsMutex_);const auto doc=readTuningLabels(cam,reference);
        auto entries=json::array();for(const auto& frame:frames)if(frame!=refName)entries.push_back(frame);
        return {{"camera",cam},{"reference_fingerprint",reference},{"frames",entries},{"labels",doc["labels"]},{"page_size",20}};
    }catch(const std::exception& e){error=e.what();return {};}
}
json App::tuningLabels(int cam,const json& body,std::string& error) {
    try {
        if(!validCam(cam))throw std::runtime_error("Неизвестная камера");
        auto& c=*cams_[cam];std::string reference;std::vector<std::string> frames;fs::path directory;cv::Size size;
        {std::lock_guard<std::mutex> lock(c.m);if(c.ref.empty())throw std::runtime_error("Нет эталона");reference=fingerprint(c.ref);frames=c.frames;directory=c.dir;size=c.ref.size();}
        requireReference(body,reference);
        if(!body.contains("labels")||!body["labels"].is_array()||body["labels"].empty()||body["labels"].size()>100)
            throw std::runtime_error("Передайте от 1 до 100 отметок");
        json validated=json::object();std::set<std::string> names;
        for(const auto& entry:body["labels"]) {
            if(!entry.is_object())throw std::runtime_error("Некорректная отметка");
            const auto frame=entry.value("frame",std::string{}),label=entry.value("label",std::string{});
            const auto source=entry.value("source",std::string("manual"));
            if(source!="manual"&&source!="inspection")throw std::runtime_error("Некорректный источник отметки");
            if(!listed(frames,frame)||!names.insert(frame).second)throw std::runtime_error("Неизвестный или повторный кадр");
            if(label!="good"&&label!="bad"&&label!="unknown")throw std::runtime_error("Отметьте: годный или брак");
            if(label=="unknown"){validated[frame]=nullptr;continue;}
            auto image=cv::imread((directory/frame/"frame.jpg").string());if(image.empty()||image.size()!=size)throw std::runtime_error("Кадр отсутствует или имеет другой размер");
            const auto hash=fingerprint(image);
            if(entry.contains("image_fingerprint")&&entry["image_fingerprint"]!=hash)throw std::runtime_error("Изображение кадра изменилось. Проверьте разметку заново.");
            const auto boxes=entry.value("regions",json::array());
            if(!boxes.is_array()||boxes.size()>16)throw std::runtime_error("Допускается до 16 областей дефекта");
            for(const auto& box:boxes) {
                if(!box.is_array()||box.size()!=4||!std::all_of(box.begin(),box.end(),[](const json& n){return n.is_number_integer();}))throw std::runtime_error("Область должна содержать целые x,y,w,h");
                const int x=box[0],y=box[1],w=box[2],h=box[3];
                if(x<0||y<0||w<1||h<1||x>=size.width||y>=size.height||w>size.width-x||h>size.height-y)throw std::runtime_error("Область дефекта выходит за кадр");
            }
            validated[frame]={{"label",label},{"regions",label=="bad"?boxes:json::array()},{"image_fingerprint",hash},{"source",source}};
        }
        std::lock_guard<std::mutex> labelsLock(tuningLabelsMutex_);auto doc=readTuningLabels(cam,reference);
        for(auto it=validated.begin();it!=validated.end();++it){if(it.value().is_null())doc["labels"].erase(it.key());else doc["labels"][it.key()]=it.value();}
        if(doc["labels"].size()>100)throw std::runtime_error("Для одного подбора допускается до 100 размеченных кадров");
        writeLabels(tuningLabelPath(cam,reference),doc);return {{"saved",true},{"reference_fingerprint",reference},{"labels",doc["labels"]}};
    }catch(const std::exception& e){error=e.what();return {};}
}
json App::tuningPreview(int cam,const json& body,std::string& error) {
    try {
        auto snapshot=tuningSnapshot(cam);requireReference(body,snapshot.referenceFingerprint);
        if(body.contains("proposal_id")) {
            const auto job=tuner_.current();
            if(!body["proposal_id"].is_string()||!job||job->snapshot.camera!=cam||job->id!=body["proposal_id"].get<std::string>())throw std::runtime_error("Результат подбора изменился");
            std::lock_guard<std::mutex> lock(job->mutex);
            if(job->state!="ready"&&job->state!="conflict"&&job->state!="applied")throw std::runtime_error("Дождитесь окончания подбора");
            if(job->state!="applied"&&snapshot.revision!=job->snapshot.revision)throw std::runtime_error("Настройки изменились. Повторите подбор.");
            snapshot=job->snapshot;snapshot.frames.clear();snapshot.params=job->proposal;
        }
        if(!body.contains("frames")||!body["frames"].is_array()||body["frames"].empty()||body["frames"].size()>20)throw std::runtime_error("Выберите от 1 до 20 кадров");
        std::vector<std::string> names;fs::path directory;
        {auto& c=*cams_[cam];std::lock_guard<std::mutex> lock(c.m);names=c.frames;directory=c.dir;}
        std::set<std::string> unique;
        for(const auto& value:body["frames"]) {
            if(!value.is_string())throw std::runtime_error("Некорректное имя кадра");const auto name=value.get<std::string>();
            if(!listed(names,name)||!unique.insert(name).second)throw std::runtime_error("Неизвестный или повторный кадр");
            auto image=cv::imread((directory/name/"frame.jpg").string());if(image.empty()||image.size()!=snapshot.reference.size())throw std::runtime_error("Кадр отсутствует или имеет другой размер");
            snapshot.frames.push_back({name,fingerprint(image),"good",image,{}});
        }
        std::atomic<bool> cancel{false};auto rows=evaluateTuning(snapshot,snapshot.params,cancel);
        auto result=assessTuning(rows,snapshot.params.rejectThreshold,1e9).json();result["reference_fingerprint"]=snapshot.referenceFingerprint;
        return result;
    }catch(const std::exception& e){error=e.what();return {};}
}
json App::tuningStart(int cam,const json& body,std::string& error) {
    try {
        if(running_)throw std::runtime_error("Остановите поток на время подбора настроек");
        auto snapshot=tuningSnapshot(cam);requireReference(body,snapshot.referenceFingerprint);
        if(body.contains("max_trials")&&!body["max_trials"].is_number_integer())throw std::runtime_error("Лимит вариантов должен быть целым числом");
        const int trials=body.value("max_trials",64);const double maxMs=body.value("max_mean_ms",100.);
        if(trials<1||trials>128||!std::isfinite(maxMs)||maxMs<1||maxMs>10000)throw std::runtime_error("Некорректный лимит подбора или времени");
        json doc;{std::lock_guard<std::mutex> labelsLock(tuningLabelsMutex_);doc=readTuningLabels(cam,snapshot.referenceFingerprint);}
        snapshot.annotationSignature=doc["labels"].dump();int good=0,bad=0;
        std::vector<std::string> frames;fs::path directory;{auto& c=*cams_[cam];std::lock_guard<std::mutex> lock(c.m);frames=c.frames;directory=c.dir;}
        for(auto it=doc["labels"].begin();it!=doc["labels"].end();++it) {
            if(!listed(frames,it.key()))throw std::runtime_error("Размеченный кадр больше недоступен");
            const auto& label=it.value();auto image=cv::imread((directory/it.key()/"frame.jpg").string());
            if(image.empty()||image.size()!=snapshot.reference.size()||fingerprint(image)!=label.value("image_fingerprint",std::string{}))throw std::runtime_error("Кадр "+it.key()+" изменился. Отметьте его заново.");
            TuningFrame frame{it.key(),fingerprint(image),label.at("label"),image,{}};
            if(frame.label=="good")++good;else if(frame.label=="bad") {
                ++bad;for(const auto& box:label.at("regions"))frame.regions.emplace_back(box[0].get<int>(),box[1].get<int>(),box[2].get<int>(),box[3].get<int>());
                if(frame.regions.empty())throw std::runtime_error("Обведите дефект на кадре "+it.key());
            }else throw std::runtime_error("Некорректная разметка");
            snapshot.frames.push_back(std::move(frame));
        }
        if(!good||!bad)throw std::runtime_error("Нужен хотя бы один годный кадр и один брак с областью дефекта");
        auto job=tuner_.start(std::move(snapshot),trials,maxMs);return job->json();
    }catch(const std::exception& e){error=e.what();return {};}
}
json App::tuningStatus(int cam,std::string& error) {
    try {
        if(!validCam(cam))throw std::runtime_error("Неизвестная камера");
        const auto job=tuner_.current();if(!job)return {{"state","none"}};
        if(job->snapshot.camera!=cam)return {{"state","none"},{"active_camera",job->snapshot.camera},{"active_state",job->json()["state"]}};
        auto result=job->json();
        auto& c=*cams_[cam];bool stale;
        {std::lock_guard<std::mutex> lock(c.m);stale=c.tuningRevision!=job->snapshot.revision;}
        {std::lock_guard<std::mutex> labelsLock(tuningLabelsMutex_);stale=stale||readTuningLabels(cam,job->snapshot.referenceFingerprint)["labels"].dump()!=job->snapshot.annotationSignature;}
        result["stale"]=result["state"]!="applied"&&stale;return result;
    }catch(const std::exception& e){error=e.what();return {};}
}
json App::tuningCancel(int cam,const std::string& id,std::string& error) {
    auto job=tuner_.current();if(!job||job->snapshot.camera!=cam||job->id!=id){error="Подбор изменился";return {};}
    job->cancel=true;return job->json();
}
json App::tuningApply(int cam,const std::string& id,std::string& error) {
    try {
        auto job=tuner_.current();if(!job||!validCam(cam)||job->snapshot.camera!=cam||job->id!=id)throw std::runtime_error("Подбор изменился. Запустите его заново.");
        InspectParams proposal;
        {std::lock_guard<std::mutex> lock(job->mutex);if(job->state!="ready"||!job->result.value("feasible",false))throw std::runtime_error("Нет подходящих настроек для применения");proposal=job->proposal;}
        // Check the actual files as well as annotation and camera versions.
        for(const auto& frame:job->snapshot.frames) {
            auto image=cv::imread((source_/("camera_"+std::to_string(cam))/frame.name/"frame.jpg").string());
            if(image.empty()||fingerprint(image)!=frame.fingerprint)throw std::runtime_error("Кадр "+frame.name+" изменился. Повторите подбор.");
        }
        {
            auto& c=*cams_[cam];std::lock_guard<std::mutex> lock(c.m);std::lock_guard<std::mutex> labelsLock(tuningLabelsMutex_);
            if(c.tuningRevision!=job->snapshot.revision||readTuningLabels(cam,job->snapshot.referenceFingerprint)["labels"].dump()!=job->snapshot.annotationSignature)
                throw std::runtime_error("Настройки, эталон, образцы или разметка изменились. Повторите подбор.");
            c.p=proposal;rebuild(c);
        }
        save();{std::lock_guard<std::mutex> lock(job->mutex);job->state="applied";job->phase="Настройки применены";}
        return {{"applied",true},{"params",tuningParameters(proposal)}};
    }catch(const std::exception& e){error=e.what();return {};}
}
}
