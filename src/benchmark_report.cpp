#include "read_number.hpp"
#include "benchmark.hpp"
#include "benchmark_data.hpp"
#include "benchmark_v3.hpp"
#include "json_reader.hpp"
#include "thumbnail_core.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>

namespace cpv::bench {
namespace {
std::string fixed(double value,int places=2){
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::fixed<<std::setprecision(places)<<value;
    return out.str();
}
const char* legacy_unit(Task t){return t==photo?"MPix/s":t==thumb?"thumb/s":"FPS";}
const char* kind(Task t){return t==photo?"Photo":t==thumb?"Thumbnail":"Animation";}
double number(const json::Json& row,const char* key){
    auto& text=json::member(row,key,json::Json::Kind::number).text;
    double n=0;
    auto end=text.data()+text.size();
    auto r=::cpv::read_number(text.data(),end,n);
    if(r.ec!=std::errc{}||r.ptr!=end||!std::isfinite(n)||n<=0||n>1e10)
        throw std::runtime_error("Invalid result.");
    return n;
}
const std::string& field(const json::Json& row,const char* name){
    return json::member(row,name,json::Json::Kind::string).text;
}
}
std::string label(const Result& r){
    if(r.task==workload)return v3::tests.at(r.index).image.name;
    auto& c=cases.at(r.index);
    return r.task==thumb?std::string(formats[c.format])+" 256 px":c.name;
}
// Retain the suites' reference rates for scoring and older saved comparisons.
// Throughput counts output pixels, including every displayed animation frame.
static constexpr auto units="GPix/s";
static double scale(const Result& r){
    if(r.task==workload){
        const auto& w=v3::tests.at(r.index);
        if(v3::latency(w))return double(w.image.w)*w.image.h/1e6; // one image per step
        return w.group==v3::photos||w.group==v3::animations||w.group==v3::hdr?1.:.001;
    }
    const auto& c=cases.at(r.index);
    if(r.task==thumb){
        auto size=thumbnail_size(c.w,c.h,256);
        return double(size.width)*size.height/1e9;
    }
    return r.task==animation?double(c.w)*c.h/1e9:.001;
}
static double throughput(const Result& r){
    if(r.task==workload&&v3::latency(v3::tests.at(r.index)))
        return r.rate>0?scale(r)/r.rate:0;
    return r.rate*scale(r);
}
std::string performance(const Result& r){
    const double g=throughput(r);
    return fixed(g,g>=1?3:g>=.01?4:g>=.00001?6:9)+" "+units;
}
std::string serialize(const Report& r,Output format){
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<std::setprecision(15);
    auto& m=r.machine;
    auto& cfg=r.config;
    const bool third=cfg.suite==Suite::cpv3;
    auto suite=suites.at(unsigned(cfg.suite));
    auto& s=r.scores;
    auto mode=modes.at(unsigned(cfg.mode)),cpu=threads.at(unsigned(cfg.execution)),isa=simd.at(unsigned(cfg.isa));
    auto instructions=selected_instructions(cfg.isa);
    const bool as_json=format==Output::json,csv=format==Output::csv;
    if(as_json){
        out<<"{\n  \"schema\":"<<(third?3:2)<<",\"suite\":\""<<suite<<"\",\"profile\":\""<<(third?v3::profile:suite_id)
           <<"\",\"viewer\":"<<std::quoted(r.version)<<",\"complete\":"<<(r.complete?"true":"false")
           <<",\"passes\":"<<r.passes<<",\n  \"cpu\":"<<std::quoted(m.cpu)<<",\"cores\":"<<m.cores
           <<",\"logical\":"<<m.logical<<",\"ram_mib\":"<<m.ram_mib<<",\"features\":"<<std::quoted(m.features)
           <<",\"peak_bytes\":"<<r.peak_bytes<<",\n  \"mode\":\""<<mode<<"\",\"threads\":\""<<cpu
           <<"\",\"simd\":\""<<isa<<"\",\"instructions\":"<<std::quoted(instructions)<<",\"minutes\":"<<cfg.minutes<<",\"formats\":"<<cfg.selected
           <<",\"requested_jobs\":"<<cfg.jobs<<",\"preparation_ms\":"<<r.preparation_ms
           <<",\"tasks\":"<<cfg.tasks<<",\n  \"scores\":{\"photo\":"<<s.photos<<",\"thumbnail\":"<<s.thumbnails
           <<",\"animation\":"<<s.animations<<",\"overall\":"<<s.overall<<"},\n  \"results\":[\n";
    }else if(csv){
        out<<"viewer,suite,cpu,cores,logical,ram_mib,features,mode,threads,simd,instructions,requested_jobs,preparation_ms,complete,passes,peak_bytes,photo_score,thumbnail_score,animation_score,overall_score,"
              "category,test,width,height,frames,workers,samples,median_ms,p95_ms,working_set_bytes,rate,unit,performance\r\n";
    }else{
        out<<"Classic Photo Benchmark   "<<suite<<"   Viewer "<<r.version<<"\r\n"<<m.cpu<<"   "<<m.cores<<" cores   "
           <<m.logical<<" logical   "<<m.ram_mib<<" MiB RAM\r\nCPU features   "<<m.features<<"\r\nInstructions   "<<instructions<<"\r\n"<<mode<<" / "<<cpu<<" / "<<isa
           <<"   Requested jobs "<<(cfg.jobs?std::to_string(cfg.jobs):cfg.execution==Threads::multi?"Auto":"1")
           <<"\r\nPreparation in memory "<<fixed(r.preparation_ms)<<" ms\r\nCompleted passes "<<r.passes<<"   Peak process memory "<<fixed(r.peak_bytes/1048576.)<<" MiB\r\n"
           <<"Photo "<<fixed(s.photos,0)<<"   Thumbnail "<<fixed(s.thumbnails,0)<<"   Animation "<<fixed(s.animations,0)
           <<"   Overall "<<fixed(s.overall,0)<<"  (0 = unrated)\r\n\r\n";
    }
    for(auto& row:r.rows){
        if((row.task==workload)!=third)throw std::runtime_error("Mixed benchmark suites");
        const auto* w=third?&v3::tests.at(row.index):nullptr;
        auto c=w?w->image:cases.at(row.index);
        auto category=w?v3::groups[w->group]:kind(row.task);
        if(as_json){
            if(&row!=r.rows.data())out<<",\n";
            out<<"    {\"id\":"<<row.index<<",\"category\":\""<<category<<"\",\"test\":\""<<label(row)
               <<"\",\"width\":"<<c.w<<",\"height\":"<<c.h<<",\"frames\":"<<c.frames
               <<",\"workers\":"<<row.workers<<",\"samples\":"<<row.samples<<",\"median_ms\":"<<row.median_ms
               <<",\"p95_ms\":"<<row.p95_ms<<",\"working_set_bytes\":"<<row.working_set<<",\"rate\":"<<throughput(row)
               <<",\"unit\":\""<<units<<"\",\"performance\":\""<<performance(row)<<"\"}";
        }else if(csv){
            out<<r.version<<","<<suite<<",\""<<m.cpu<<"\","<<m.cores<<','<<m.logical<<','<<m.ram_mib<<','<<m.features
               <<','<<mode<<','<<cpu<<','<<isa<<','<<instructions<<','<<cfg.jobs<<','<<r.preparation_ms<<','<<r.complete<<','<<r.passes<<','<<r.peak_bytes<<','<<s.photos
               <<','<<s.thumbnails<<','<<s.animations<<','<<s.overall<<','<<category<<','<<label(row)
               <<','<<c.w<<','<<c.h<<','<<c.frames<<','<<row.workers<<','<<row.samples<<','<<row.median_ms
               <<','<<row.p95_ms<<','<<row.working_set<<','<<throughput(row)<<','<<units<<','<<performance(row)<<"\r\n";
        }else{
            out<<category<<" / "<<label(row)<<"   "<<performance(row);
            out<<"   median "<<fixed(row.median_ms)<<" ms   p95 "<<fixed(row.p95_ms)<<" ms   "
               <<fixed(row.working_set/1048576.)<<" MiB   "<<row.workers<<" worker(s)   "<<row.samples<<" samples\r\n";
        }
    }
    if(as_json)out<<"\n  ]\n}\n";
    return out.str();
}
Report read_comparison(std::string_view text,const Report& current)try{
    using namespace json;
    auto root=Parser(text,128*1024).parse();
    auto require=[](bool ok){if(!ok)throw std::runtime_error("Invalid benchmark report.");};
    const bool third=current.config.suite==Suite::cpv3;
    require(current.complete&&current.config.mode!=Mode::stress&&integer(root,"schema")==unsigned(third?3:2)&&
        field(root,"suite")==suites.at(unsigned(current.config.suite))&&field(root,"profile")== (third?v3::profile:suite_id)&&member(root,"complete",Json::Kind::boolean).boolean);
    Report r;
    r.version=field(root,"viewer");
    require(!r.version.empty()&&r.version.size()<24&&r.version.find_first_not_of("0123456789.")==std::string::npos);
    auto& cfg=r.config;
    cfg.suite=current.config.suite;
    auto choice=[&](auto& options,const char* key){
        auto it=std::ranges::find(options,field(root,key));
        require(it!=options.end());return unsigned(it-options.begin());
    };
    cfg.mode=Mode(choice(modes,"mode"));
    cfg.execution=Threads(choice(threads,"threads"));
    cfg.isa=Simd(choice(simd,"simd"));
    require(cfg.execution==current.config.execution&&cfg.isa==current.config.isa&&
            integer(root,"requested_jobs")==current.config.jobs);
    cfg.jobs=current.config.jobs;
    require(cfg.mode==current.config.mode&&integer(root,"formats")==current.config.selected&&
            integer(root,"tasks")==current.config.tasks);
    cfg.selected=current.config.selected;cfg.tasks=current.config.tasks;
    const auto& rows=member(root,"results",Json::Kind::array).array;
    require(rows.size()==current.rows.size());
    for(const auto& item:rows){
        const auto& ref=current.rows.at(r.rows.size());
        require((ref.task==workload)==third);
        const auto* w=third?&v3::tests.at(ref.index):nullptr;
        auto c=w?w->image:cases.at(ref.index);
        if(w)require(field(item,"test")==c.name);
        require(integer(item,"id")==ref.index&&field(item,"category")==(w?v3::groups[w->group]:kind(ref.task))&&
            integer(item,"width")==c.w&&integer(item,"height")==c.h&&
            integer(item,"frames")==c.frames);
        Result row{ref.index,ref.task};
        row.rate=number(item,"rate");
        row.median_ms=number(item,"median_ms");
        row.p95_ms=number(item,"p95_ms");
        const auto& name=field(item,"unit");
        if(name==units){
            if(w&&v3::latency(*w)){
                require(std::abs(row.rate*row.median_ms-scale(row))<=scale(row)*1e-10);
                row.rate=row.median_ms;
            }else row.rate/=scale(row);
            require(row.rate>0&&row.rate<=1e10);
        }else{
            require(name==(w?v3::legacy_unit(*w):legacy_unit(ref.task)));
            if(w&&v3::latency(*w))require(row.rate==row.median_ms);
        }
        auto workers=integer(item,"workers"),samples=integer(item,"samples");
        require(row.p95_ms>=row.median_ms&&workers>=1&&workers<=64&&workers==ref.workers&&
                samples==workers*(cfg.mode==Mode::extended?21:5));
        row.workers=unsigned(workers);row.samples=unsigned(samples);
        r.rows.push_back(row);
    }
    r.complete=true;
    r.scores=score(r.rows);
    return r;
}catch(const std::exception&){
    throw std::runtime_error(std::string("Choose a completed ")+suites.at(unsigned(current.config.suite))+" JSON report with the same mode, threads, worker counts, SIMD and tests.");
}
}
