#include "tiff_metadata.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <chrono>
#include <iomanip>
#include <locale>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
namespace cpv {
namespace {
using F=PropertyField;using B=std::span<const std::uint8_t>;using U=std::uint64_t;
constexpr U max_entries=4096,max_pages=1024,max_text=4096,max_value=16u*1024u*1024u;
struct Bad {};
struct Entry {unsigned type;U count;B data;};
struct Directory {std::map<unsigned,Entry> tags;std::set<unsigned> seen;U next{};};
struct Reader {
    B b;bool little{},big{};U first{},header{},count_bytes{},entry_bytes{},field_bytes{};
    B at(U p,U n)const{if(p>b.size()||n>b.size()-p)throw Bad{};return b.subspan(static_cast<std::size_t>(p),static_cast<std::size_t>(n));}
    U number(B a,unsigned n)const{
        if(n>a.size()||n>8)throw Bad{};
        U x=0;for(unsigned i=0;i<n;++i)x=(x<<8)|a[little?n-1-i:i];return x;
    }
    U get(U p,unsigned n)const{return number(at(p,n),n);}
    explicit Reader(B data):b(data){
        if(b.size()<8||b.size()>256u*1024u*1024u)throw Bad{};
        little=b[0]=='I'&&b[1]=='I';
        if(!little&&!(b[0]=='M'&&b[1]=='M'))throw Bad{};
        auto magic=get(2,2);big=magic==43;if(magic!=42&&!big)throw Bad{};
        if(big&&(get(4,2)!=8||get(6,2)!=0))throw Bad{};
        header=big?16:8;count_bytes=big?8:2;entry_bytes=big?20:12;field_bytes=big?8:4;
        first=get(big?8:4,static_cast<unsigned>(field_bytes));
    }
    Directory directory(U off)const{
        if(off<header||(off&1))throw Bad{};
        auto n=get(off,static_cast<unsigned>(count_bytes));
        if(n>max_entries)throw Bad{};
        at(off+count_bytes,n*entry_bytes+field_bytes);
        Directory d;
        for(U i=0;i<n;++i){
            auto p=off+count_bytes+i*entry_bytes;
            unsigned tag=static_cast<unsigned>(get(p,2)),type=static_cast<unsigned>(get(p+2,2));
            if(!d.seen.insert(tag).second){d.tags.erase(tag);continue;}
            U count=get(p+4,static_cast<unsigned>(field_bytes)),value=p+4+field_bytes;
            constexpr unsigned widths[]{0,1,1,2,4,8,1,1,2,4,8,4,8,4,0,0,8,8,8};
            if(type>=std::size(widths)||!widths[type]||(!big&&type>=16)||!count||count>max_value/widths[type])continue;
            auto size=count*widths[type];
            try{
                U start=size<=field_bytes?value:get(value,static_cast<unsigned>(field_bytes));
                if(size>field_bytes&&start<header)continue;
                d.tags.emplace(tag,Entry{type,count,at(start,size)});
            }catch(const Bad&){}
        }
        d.next=get(off+count_bytes+n*entry_bytes,static_cast<unsigned>(field_bytes));
        return d;
    }
    const Entry* entry(const Directory& d,unsigned tag)const{
        auto i=d.tags.find(tag);return i==d.tags.end()?nullptr:&i->second;
    }
    std::optional<U> integer(const Directory& d,unsigned tag,U index=0,U count=1)const{
        auto e=entry(d,tag);
        if(!e||e->count!=count||index>=count)return {};
        unsigned n=e->type==1?1:e->type==3?2:(e->type==4||e->type==13)?4:(e->type==16||e->type==18)?8:0;
        if(!n)return {};
        return number(e->data.subspan(static_cast<std::size_t>(index*n),n),n);
    }
    std::optional<U> pointer(const Directory& d,unsigned tag)const{
        auto e=entry(d,tag);
        if(!e||(e->type!=4&&e->type!=13&&e->type!=16&&e->type!=18))return {};
        return integer(d,tag);
    }
    std::string ascii(const Directory& d,unsigned tag)const{
        auto e=entry(d,tag);if(!e||e->type!=2||e->count>max_text||e->data.back()!=0)return {};
        auto end=std::find(e->data.begin(),e->data.end(),0);
        if(std::any_of(end,e->data.end(),[](auto c){return c!=0;}))return {};
        // TIFF ASCII is seven-bit; do not guess a vendor code page.
        for(auto i=e->data.begin();i!=end;++i)if(*i<32||*i>126)return {};
        return std::string(e->data.begin(),end);
    }
    struct Rational {std::int64_t a,b;};
    std::optional<Rational> rational(const Directory& d,unsigned tag,U index=0,U count=1)const{
        auto e=entry(d,tag);if(!e||e->count!=count||index>=count||(e->type!=5&&e->type!=10))return {};
        auto a=static_cast<std::uint32_t>(number(e->data.subspan(static_cast<std::size_t>(index*8),4),4));
        auto z=static_cast<std::uint32_t>(number(e->data.subspan(static_cast<std::size_t>(index*8+4),4),4));
        std::int64_t x=a,y=z;
        if(e->type==10){x=std::bit_cast<std::int32_t>(a);y=std::bit_cast<std::int32_t>(z);}
        if(!y)return {};if(y<0){x=-x;y=-y;}return Rational{x,y};
    }
};
std::string decimal(long double x,unsigned precision=4){
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::fixed<<std::setprecision(precision)<<x;
    auto v=s.str();while(v.back()=='0')v.pop_back();if(v.back()=='.')v.pop_back();
    return v=="-0"?"0":v;
}
std::string date(const Reader& r,const Directory& d,unsigned tag,unsigned sub,unsigned zone){
    auto t=r.ascii(d,tag);
    auto digits=[](std::string_view v){return !v.empty()&&std::all_of(v.begin(),v.end(),[](char c){return c>='0'&&c<='9';});};
    if(t.size()!=19||t[4]!=':'||t[7]!=':'||t[10]!=' '||t[13]!=':'||t[16]!=':')return {};
    for(auto pos:{0u,5u,8u,11u,14u,17u})if(!digits(std::string_view(t).substr(pos,pos==0?4:2)))return {};
    int year=std::stoi(t.substr(0,4)),month=std::stoi(t.substr(5,2)),day=std::stoi(t.substr(8,2));
    constexpr int days[]{0,31,28,31,30,31,30,31,31,30,31,30,31};
    if(!year||month<1||month>12||day<1||day>days[month]+(month==2&&year%4==0&&(year%100!=0||year%400==0))||
        std::stoi(t.substr(11,2))>23||std::stoi(t.substr(14,2))>59||std::stoi(t.substr(17,2))>59)return {};
    t[4]=t[7]='-';
    auto fraction=r.ascii(d,sub);if(fraction.size()<=32&&digits(fraction))t+="."+fraction;
    auto offset=r.ascii(d,zone);
    if(offset.size()==6&&(offset[0]=='+'||offset[0]=='-')&&offset[3]==':'&&digits(std::string_view(offset).substr(1,2))&&digits(std::string_view(offset).substr(4,2))&&std::stoi(offset.substr(1,2))<=23&&std::stoi(offset.substr(4,2))<=59)t+=" "+offset;
    return t;
}
void choice(ImageProperties& p,F f,std::optional<U> v,std::initializer_list<std::pair<U,const char*>> names){
    if(v)for(auto [id,name]:names)if(*v==id){p.add(f,name);return;}
}
void rational_field(ImageProperties& p,F f,const Reader& r,const Directory& d,unsigned tag,const char* suffix,bool signed_value=false,bool allow_zero=false){
    if(auto q=r.rational(d,tag);q&&(signed_value||q->a>=0)&&(allow_zero||q->a!=0))
        p.add(f,decimal(static_cast<long double>(q->a)/q->b,8)+suffix);
}
void camera(ImageProperties& p,const Reader& r,const Directory& d){
    for(auto [tag,f]:std::initializer_list<std::pair<unsigned,F>>{{271,F::make},{272,F::model},{305,F::software},{315,F::artist},{33432,F::copyright},{42032,F::owner},{42033,F::body_serial},{42035,F::lens_make},{42036,F::lens_model},{42037,F::lens_serial}})
        p.add(f,r.ascii(d,tag));
    if(auto iso=r.integer(d,34855);iso&&*iso>0&&*iso<65535)p.add(F::iso,std::to_string(*iso));
    if(auto iso=r.integer(d,34867);iso&&*iso>0)p.add(F::iso,std::to_string(*iso));
    if(auto q=r.rational(d,33434);q&&q->a>0){
        auto g=std::gcd(q->a,q->b);auto a=q->a/g,b=q->b/g;
        p.add(F::exposure,a<b?std::to_string(a)+"/"+std::to_string(b)+" s":decimal(static_cast<long double>(a)/b,8)+" s");
    }
    if(auto q=r.rational(d,33437);q&&q->a>0)p.add(F::aperture,"f/"+decimal(static_cast<long double>(q->a)/q->b));
    rational_field(p,F::focal_length,r,d,37386," mm");
    rational_field(p,F::exposure_bias,r,d,37380," EV",true,true);
    rational_field(p,F::brightness,r,d,37379," APEX",true,true);
    if(auto q=r.rational(d,37381);q&&q->a>=0){auto apex=static_cast<long double>(q->a)/q->b;if(apex<=32)p.add(F::max_aperture,"f/"+decimal(std::exp2(apex/2)));}
    if(auto q=r.rational(d,37382);q&&q->a>0){if(q->a==0xffffffffLL)p.add(F::subject_distance,"Infinity");else p.add(F::subject_distance,decimal(static_cast<long double>(q->a)/q->b)+" m");}
    rational_field(p,F::digital_zoom,r,d,41988,"x");
    if(auto v=r.integer(d,41989);v&&*v)p.add(F::focal_35,std::to_string(*v)+" mm");
    if(auto v=r.integer(d,37385);v&&*v<=127)p.add(F::flash,(*v&1)?"Fired":"Did not fire");
    choice(p,F::white_balance,r.integer(d,41987),{{0,"Auto"},{1,"Manual"}});
    choice(p,F::exposure_program,r.integer(d,34850),{{1,"Manual"},{2,"Normal program"},{3,"Aperture priority"},{4,"Shutter priority"},{5,"Creative program"},{6,"Action program"},{7,"Portrait mode"},{8,"Landscape mode"}});
    choice(p,F::exposure_mode,r.integer(d,41986),{{0,"Auto"},{1,"Manual"},{2,"Auto bracket"}});
    choice(p,F::metering,r.integer(d,37383),{{1,"Average"},{2,"Center-weighted average"},{3,"Spot"},{4,"Multi-spot"},{5,"Pattern"},{6,"Partial"},{255,"Other"}});
    choice(p,F::light_source,r.integer(d,37384),{{1,"Daylight"},{2,"Fluorescent"},{3,"Tungsten"},{4,"Flash"},{9,"Fine weather"},{10,"Cloudy"},{11,"Shade"},{12,"Daylight fluorescent"},{13,"Day white fluorescent"},{14,"Cool white fluorescent"},{15,"White fluorescent"},{17,"Standard light A"},{18,"Standard light B"},{19,"Standard light C"},{20,"D55"},{21,"D65"},{22,"D75"},{23,"D50"},{24,"ISO studio tungsten"},{255,"Other"}});
    choice(p,F::scene_capture,r.integer(d,41990),{{0,"Standard"},{1,"Landscape"},{2,"Portrait"},{3,"Night scene"}});
    choice(p,F::contrast,r.integer(d,41992),{{0,"Normal"},{1,"Soft"},{2,"Hard"}});
    choice(p,F::saturation,r.integer(d,41993),{{0,"Normal"},{1,"Low"},{2,"High"}});
    choice(p,F::sharpness,r.integer(d,41994),{{0,"Normal"},{1,"Soft"},{2,"Hard"}});
    choice(p,F::sensing_method,r.integer(d,41495),{{2,"One-chip color area"},{3,"Two-chip color area"},{4,"Three-chip color area"},{5,"Color sequential area"},{7,"Trilinear"},{8,"Color sequential linear"}});
    if(auto e=r.entry(d,36864);e&&e->type==7&&e->count==4&&std::all_of(e->data.begin(),e->data.end(),[](auto c){return c>='0'&&c<='9';}))
        p.add(F::exif_version,std::string(e->data.begin(),e->data.end()));
    std::array<std::string,4> lens{};bool valid=true;
    for(unsigned i=0;i<4;++i){auto q=r.rational(d,42034,i,4);if(!q||q->a<=0){valid=false;break;}lens[i]=decimal(static_cast<long double>(q->a)/q->b);}
    if(valid)p.add(F::lens_spec,lens[0]+"-"+lens[1]+" mm, f/"+lens[2]+"-"+lens[3]);
}

 // Additional standard ExifIFD fields; exact declared TIFF types only.
std::optional<U> typed_integer(const Reader& r,const Directory& d,unsigned tag,unsigned type){
    auto e=r.entry(d,tag);
    return e&&e->type==type?r.integer(d,tag):std::nullopt;
}
std::optional<Reader::Rational> typed_rational(const Reader& r,const Directory& d,unsigned tag,unsigned type){
    auto e=r.entry(d,tag);
    return e&&e->type==type?r.rational(d,tag):std::nullopt;
}
void extended_camera(ImageProperties& p,const Reader& r,const Directory& d){
    auto short_tag=[&](unsigned tag){return typed_integer(r,d,tag,3);};
    auto rational=[&](unsigned tag,unsigned type=5){return typed_rational(r,d,tag,type);};
    // Prefer directly recorded ExposureTime and FNumber. Only if the tags
    // are absent, use the standard APEX relationship and mark the conversion.
    if(!d.seen.contains(33434))if(auto q=rational(37377,10);q){
        auto v=static_cast<long double>(q->a)/q->b;
        if(v>=-24&&v<=24)p.add(F::exposure,"~"+decimal(std::exp2(-v),12)+" s (APEX)");
    }
    if(!d.seen.contains(33437))if(auto q=rational(37378);q){
        auto v=static_cast<long double>(q->a)/q->b;
        if(v>=0&&v<=32)p.add(F::aperture,"~f/"+decimal(std::exp2(v/2))+" (APEX)");
    }
    // Interpret the standardized flash codes only, not reserved bit patterns.
    if(auto v=short_tag(37385);v){
        constexpr unsigned codes[]{0,1,5,7,8,9,13,15,16,20,24,25,29,31,32,48,65,69,71,73,77,79,80,88,89,93,95};
        if(std::find(std::begin(codes),std::end(codes),*v)!=std::end(codes)){
            auto mode=(*v>>3)&3,ret=(*v>>1)&3;
            if(mode)p.add(F::flash_mode,mode==1?"Compulsory firing":mode==2?"Compulsory suppression":"Auto");
            if(ret==2||ret==3)p.add(F::flash_return,ret==2?"Not detected":"Detected");
            p.add(F::flash_function,(*v&32)?"Not present":"Present");
            if(!(*v&32))p.add(F::red_eye,(*v&64)?"Yes":"No");
        }
    }
    if(auto q=rational(41483);q&&q->a>=0)p.add(F::flash_energy,decimal(static_cast<long double>(q->a)/q->b,8)+" BCPS");
    if(auto q=rational(41493);q&&q->a>0)p.add(F::exposure_index,decimal(static_cast<long double>(q->a)/q->b,8));
    auto x=rational(41486),y=rational(41487);auto unit=short_tag(41488);
    if(x&&y&&x->a>0&&y->a>0&&unit&&(*unit==2||*unit==3))
        p.add(F::focal_plane_resolution,decimal(static_cast<long double>(x->a)/x->b,8)+" x "+decimal(static_cast<long double>(y->a)/y->b,8)+(*unit==2?" pixels/in":" pixels/cm"));
    choice(p,F::subject_distance_range,short_tag(41996),{{1,"Macro"},{2,"Close view"},{3,"Distant view"}});
    choice(p,F::gain_control,short_tag(41991),{{0,"None"},{1,"Low gain up"},{2,"High gain up"},{3,"Low gain down"},{4,"High gain down"}});
    choice(p,F::custom_rendered,short_tag(41985),{{0,"Normal process"},{1,"Custom process"}});
    auto undefined_byte=[&](unsigned tag)->std::optional<U>{
        auto e=r.entry(d,tag);if(!e||e->type!=7||e->count!=1)return {};return e->data[0];
    };
    choice(p,F::file_source,undefined_byte(41728),{{3,"Digital still camera"}});
    choice(p,F::scene_type,undefined_byte(41729),{{1,"Directly photographed"}});
}
void interoperability(ImageProperties& p,const Reader& r,const Directory& d){
    auto index=r.ascii(d,1);
    if(index=="R98"||index=="R03"||index=="THM")p.add(F::interoperability_index,index);
    if(auto e=r.entry(d,2);e&&e->type==7&&e->count==4&&
       std::all_of(e->data.begin(),e->data.end(),[](auto c){return c>='0'&&c<='9';}))
        p.add(F::interoperability_version,std::string(e->data.begin(),e->data.end()));
}

 // Canon classic headerless MakerNote IFD, outer TIFF byte order and
// TIFF-relative offsets. Only three documented ASCII tags are admitted.
// Unlike a general TIFF directory, never read a value outside this note.
void canon_makernote(ImageProperties& p,const Reader& r,const Directory& root,const Directory& exif){
    if(r.big||r.ascii(root,271)!="Canon")return;
    if(exif.seen.contains(271)&&r.ascii(exif,271)!="Canon")return;
    auto e=r.entry(exif,37500);
    if(!e||e->type!=7||e->count<6||e->count>max_value)return;
    B note=e->data;
    auto start=static_cast<U>(note.data()-r.b.data());
    if(start<r.header||(start&1))return;
    const auto end=start+note.size();
    auto n=r.number(note,2);
    if(!n||n>512||n>(note.size()-6)/12)return;
    const U table_size=2+n*12+4;
    // Nonzero next IFD occurs in some other Canon variants; not supported.
    if(r.number(note.subspan(static_cast<std::size_t>(table_size-4)),4)!=0)return;
    // Reject aliases into either enclosing directory's table. Offsets are
    // never chased into a different TIFF directory or unrelated payload.
    auto intersects=[&](U off){
        auto count=r.get(off,2);
        U size=2+count*12+4;
        return start<off+size&&off<end;
    };
    auto exif_off=r.pointer(root,34665);
    if(!exif_off||intersects(r.first)||intersects(*exif_off))return;
    std::array<unsigned,3> seen{};
    std::array<std::string,3> values{};
    for(U i=0;i<n;++i){
        auto entry=note.subspan(static_cast<std::size_t>(2+i*12),12);
        auto tag=r.number(entry,2);
        unsigned k=tag==7?0:tag==9?1:tag==0x95?2:3;
        if(k==3)continue;
        if(++seen[k]!=1){values[k].clear();continue;}
        auto count=r.number(entry.subspan(4),4);
        if(r.number(entry.subspan(2),2)!=2||count<2||count>max_text)continue;
        B bytes;
        if(count<=4)bytes=entry.subspan(8,static_cast<std::size_t>(count));
        else{
            U off=r.number(entry.subspan(8),4);
            if(off<start+table_size||off>end||count>end-off)continue;
            bytes=note.subspan(static_cast<std::size_t>(off-start),static_cast<std::size_t>(count));
        }
        if(bytes.back()!=0)continue;
        auto zero=std::find(bytes.begin(),bytes.end(),0);
        if(std::any_of(zero,bytes.end(),[](auto c){return c!=0;})||
           std::any_of(bytes.begin(),zero,[](auto c){return c<32||c>126;}))continue;
        values[k]=std::string(bytes.begin(),zero);
    }
    // Standard EXIF has already been parsed; ImageProperties is first-valid
    // wins, so owner/lens never replace a valid standard field.
    p.add(F::firmware,values[0]);
    p.add(F::owner,values[1]);
    p.add(F::lens_model,values[2]);
}

void gps(ImageProperties& p,const Reader& r,const Directory& d){
    auto rational=[&](unsigned tag,U i=0,U n=1)->std::optional<long double>{
        auto e=r.entry(d,tag);if(!e||e->type!=5)return {};
        auto q=r.rational(d,tag,i,n);if(!q||q->a<0)return {};
        return static_cast<long double>(q->a)/q->b;
    };
    auto ref=[&](unsigned tag){return r.ascii(d,tag);};
    auto coordinate=[&](F field,unsigned tag,unsigned ref_tag,unsigned limit,char positive,char negative){
        auto a=rational(tag,0,3),m=rational(tag,1,3),sec=rational(tag,2,3);
        auto direction=ref(ref_tag);
        if(!a||!m||!sec||*a>limit||*m>=60||*sec>=60||direction.size()!=1||
            (direction[0]!=positive&&direction[0]!=negative))return;
        if(*a==limit&&(*m!=0||*sec!=0))return;
        auto v=*a+*m/60+*sec/3600;if(v>limit)return;
        if(direction[0]==negative)v=-v;
        p.add(field,decimal(v,8));
    };
    coordinate(F::gps_latitude,2,1,90,'N','S');
    coordinate(F::gps_longitude,4,3,180,'E','W');
    if(auto altitude=rational(6);altitude){
        auto e=r.entry(d,5);auto sign=r.integer(d,5);
        if(e&&e->type==1&&sign&&*sign<=1)p.add(F::gps_altitude,decimal(*sign?-*altitude:*altitude)+" m");
    }
    auto angle=[&](F field,unsigned tag,unsigned ref_tag){
        auto a=rational(tag);auto dir=ref(ref_tag);
        if(a&&*a<360&&(dir=="T"||dir=="M"))p.add(field,decimal(*a)+" deg ("+(dir=="T"?"true":"magnetic")+")");
    };
    angle(F::gps_direction,17,16);angle(F::gps_track,15,14);
    if(auto speed=rational(13);speed){
        auto unit=ref(12);
        if(unit=="K"||unit=="M"||unit=="N")p.add(F::gps_speed,decimal(*speed)+(unit=="K"?" km/h":unit=="M"?" mph":" knots"));
    }
    if(auto accuracy=rational(31);accuracy)p.add(F::gps_accuracy,decimal(*accuracy)+" m");
    if(auto dop=rational(11);dop)p.add(F::gps_dop,decimal(*dop));
    p.add(F::gps_datum,ref(18));
    auto status=ref(9);if(status=="A"||status=="V")p.add(F::gps_status,status=="A"?"Measurement active":"Measurement void");
    auto mode=ref(10);if(mode=="2"||mode=="3")p.add(F::gps_mode,mode+"D");
    auto day=ref(29);
    auto digits=[](std::string_view s){return std::all_of(s.begin(),s.end(),[](char c){return c>='0'&&c<='9';});};
    if(day.size()!=10||day[4]!=':'||day[7]!=':'||!digits(std::string_view(day).substr(0,4))||
        !digits(std::string_view(day).substr(5,2))||!digits(std::string_view(day).substr(8,2)))return;
    using namespace std::chrono;
    auto y=std::stoi(day.substr(0,4));auto m=std::stoi(day.substr(5,2));auto date=std::stoi(day.substr(8,2));
    if(!y||!year_month_day{year{y},month{static_cast<unsigned>(m)},std::chrono::day{static_cast<unsigned>(date)}}.ok())return;
    auto h=rational(7,0,3),min=rational(7,1,3),sec=rational(7,2,3);
    if(!h||!min||!sec||*h>=24||*min>=60||*sec>=60||std::floor(*h)!=*h||std::floor(*min)!=*min)return;
    auto seconds=decimal(*sec,8);
    // Do not round into a different minute.
    if(seconds=="60")return;
    auto two=[](unsigned n){return (n<10?"0":"")+std::to_string(n);};
    day[4]=day[7]='-';
    p.add(F::gps_date,day+" "+two(static_cast<unsigned>(*h))+":"+two(static_cast<unsigned>(*min))+":"+((seconds.size()==1||seconds[1]=='.')?"0":"")+seconds+" UTC");
}

void geometry(ImageProperties& p,const Reader& r,const Directory& d,unsigned dw,unsigned dh){
    auto w=r.integer(d,256),h=r.integer(d,257);
    if(w&&h&&*w&&*h&&(*w!=dw||*h!=dh))p.add(F::source_resolution,std::to_string(*w)+" x "+std::to_string(*h));
    auto spp=r.integer(d,277);if(!d.seen.contains(277))spp=1;
    if(spp&&*spp&&*spp<=16)p.add(F::channels,std::to_string(*spp));
    if(auto e=r.entry(d,258);e&&e->type==3&&e->count<=16&&(!spp||e->count==*spp)){
        std::string bits;bool valid=true;
        for(U i=0;i<e->count;++i){auto n=r.integer(d,258,i,e->count);if(!n||!*n||*n>64){valid=false;break;}if(i)bits+="/";bits+=std::to_string(*n);}
        if(valid){auto slash=bits.find('/');bool same=true;auto first=r.integer(d,258,0,e->count);for(U i=1;i<e->count;++i)same&=r.integer(d,258,i,e->count)==first;
            if(same&&slash!=std::string::npos)bits.resize(slash);p.add(F::bit_depth,bits+" bits per sample");}
    }
    else if(!d.seen.contains(258))p.add(F::bit_depth,"1 bits per sample");
    auto compression=r.integer(d,259);if(!d.seen.contains(259))compression=1;
    choice(p,F::codec,compression,{{1,"Uncompressed"},{2,"CCITT RLE"},{3,"CCITT Group 3"},{4,"CCITT Group 4"},{5,"LZW"},{7,"JPEG"},{8,"DEFLATE"},{32946,"DEFLATE"},{32773,"PackBits"}});
    if(compression){if(*compression==7)p.add(F::compression,"Lossy");else if(*compression==1)p.add(F::compression,"Uncompressed");else if(*compression==2||*compression==3||*compression==4||*compression==5||*compression==8||*compression==32946||*compression==32773)p.add(F::compression,"Lossless");}
    auto photo=r.integer(d,262);
    choice(p,F::color_model,photo,{{0,"Grayscale (WhiteIsZero)"},{1,"Grayscale (BlackIsZero)"},{2,"RGB"},{3,"Indexed"},{5,"CMYK"},{6,"YCbCr"}});
    if(photo&&*photo==6){auto x=r.integer(d,530,0,2),y=r.integer(d,530,1,2);if(!d.seen.contains(530)){x=2;y=2;}
        if(x&&y){if(*x==1&&*y==1)p.add(F::chroma,"4:4:4");if(*x==2&&*y==1)p.add(F::chroma,"4:2:2");if(*x==2&&*y==2)p.add(F::chroma,"4:2:0");}}
    choice(p,F::alpha,r.integer(d,338),{{1,"Associated alpha"},{2,"Unassociated alpha"}});
    if(!d.seen.contains(338)&&photo&&spp&&((*photo<=1&&*spp==1)||(*photo==2&&*spp==3)||(*photo==3&&*spp==1)||(*photo==5&&*spp==4)||(*photo==6&&*spp==3)))p.add(F::alpha,"None");
    if(auto icc=r.entry(d,34675);icc&&icc->type==7&&icc->data.size()>=128){
        // ICC length is always big-endian, irrespective of TIFF byte order.
        auto b=icc->data;U n=0;for(unsigned i=0;i<4;++i)n=(n<<8)|b[i];
        if(n==b.size()&&b[36]=='a'&&b[37]=='c'&&b[38]=='s'&&b[39]=='p')p.add(F::profile,"ICC profile embedded");
    }
}
void orientation_dpi(ImageProperties& p,const Reader& r,const Directory& d){
    choice(p,F::orientation,r.integer(d,274),{{1,"Top-left"},{2,"Top-right (mirrored)"},{3,"Bottom-right"},{4,"Bottom-left (mirrored)"},{5,"Left-top (mirrored)"},{6,"Right-top"},{7,"Right-bottom (mirrored)"},{8,"Left-bottom"}});
    auto unit=r.integer(d,296);auto x=r.rational(d,282),y=r.rational(d,283);
    if(unit&&(*unit==2||*unit==3)&&x&&y&&x->a>0&&y->a>0){
        long double scale=*unit==3?2.54L:1;
        p.add(F::dpi,decimal(scale*x->a/x->b)+" x "+decimal(scale*y->a/y->b));
    }
}
}
void inspect_tiff_metadata(ImageProperties& p,B b,bool standalone,unsigned dw,unsigned dh){
    try{
        Reader r(b);auto root=r.directory(r.first);
        if(standalone)geometry(p,r,root,dw,dh);
        camera(p,r,root);orientation_dpi(p,r,root);
        std::optional<Directory> exif;
        auto off=r.pointer(root,34665);
        if(off&&*off!=r.first&&*off!=root.next){try{exif=r.directory(*off);}catch(const Bad&){}}
        auto gps_off=r.pointer(root,34853);
        if(exif){
            camera(p,r,*exif);
            extended_camera(p,r,*exif);
            canon_makernote(p,r,root,*exif);
            auto interop=r.pointer(*exif,40965);
            // Only a distinct, bounded directory linked by ExifIFD; never
            // follow the interoperability next-IFD pointer or MakerNote bytes.
            if(interop&&*interop!=r.first&&*interop!=root.next&&*interop!=*off&&
               *interop!=exif->next&&(!gps_off||*interop!=*gps_off)){
                try{auto d=r.directory(*interop);if(d.next==0)interoperability(p,r,d);}catch(const Bad&){}
            }
        }
        if(gps_off&&*gps_off!=r.first&&*gps_off!=root.next&&(!off||*gps_off!=*off)){
            try{gps(p,r,r.directory(*gps_off));}catch(const Bad&){}
        }
        // Capture dates belong to ExifIFD. IFD0 modification date is separate.
        if(exif){p.add(F::capture_date,date(r,*exif,36867,37521,36881));p.add(F::digitized_date,date(r,*exif,36868,37522,36882));}
        auto modified=date(r,root,306,37520,36880);
        if(exif&&modified.size()==19){
            // OffsetTime and SubSecTime are normally stored in ExifIFD.
            auto combined=root;
            for(auto tag:{37520u,36880u})if(auto e=r.entry(*exif,tag);e&&!combined.tags.contains(tag))combined.tags.emplace(tag,*e);
            modified=date(r,combined,306,37520,36880);
        }
        p.add(F::metadata_modified,modified);
        if(standalone){
            std::set<U> visited{r.first};auto next=root.next;U pages=1;
            bool valid=true;
            while(next){
                if(visited.size()>=max_pages||!visited.insert(next).second||(off&&next==*off)){valid=false;break;}
                try{
                    const auto child=r.directory(next);
                    next=child.next;
                    if(!(r.integer(child,254).value_or(0)&5))++pages;
                }catch(const Bad&){valid=false;break;}
            }
            if(valid)p.add(F::page_count,std::to_string(pages));
        }
    }catch(const Bad&){}
}
}
