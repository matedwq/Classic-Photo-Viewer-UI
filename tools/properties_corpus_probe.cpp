// Test-only: compare independently authored expectations with the native model.
#include "image_properties.hpp"
#include "image_decode.hpp"
#include "apng.hpp"
#include "apng_playback.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>
namespace fs=std::filesystem;
using namespace cpv;
using Bytes=std::vector<std::uint8_t>;
void require(bool v,const std::string& s){if(!v)throw std::runtime_error(s);}
Bytes read(const fs::path& p){
    std::ifstream in(p,std::ios::binary);require(bool(in),"open "+p.string());
    return Bytes(std::istreambuf_iterator<char>(in),{});
}
std::vector<std::string> split(std::string s){
    if(!s.empty()&&s.back()=='\r')s.pop_back();
    std::vector<std::string> a;std::size_t p=0;
    for(;;){auto n=s.find('\t',p);a.push_back(s.substr(p,n-p));if(n==std::string::npos)return a;p=n+1;}
}
int main(int argc,char** argv){try{
    require(argc==2,"usage: properties_corpus_probe <fixture directory>");
    fs::path dir(argv[1]);std::ifstream manifest(dir/"expect.tsv");
    require(bool(manifest),"expect.tsv");
    std::map<std::string,std::map<std::string,std::string>> expectations;
    for(std::string line;std::getline(manifest,line);){
        auto a=split(line);require(a.size()==3&&!a[0].empty()&&!a[1].empty(),"manifest row");
        require(expectations[a[0]].emplace(a[1],a[2]).second,"duplicate expectation");
    }
    require(expectations.size()==23,"fixture matrix incomplete");
    unsigned checks=0,failedChecks=0,passedFixtures=0,failedFixtures=0;
    for(const auto& [name,expected]:expectations){
        std::cout<<"Inspecting "<<name<<std::endl;
        std::string phase="read";
        const auto previousFailures=failedChecks;
        try{
        auto path=dir/name;auto b=read(path);
        phase="decode";
        Image image;
        // Follow the viewer's APNG path instead of first running the static
        // decoder on an animation and requiring two different admissions.
        if(has_apng_control(b)){ApngPlayback p(decode_apng(b));image=p.image();}
        else image=decode_image(b);
        phase="raster";
        require(image.width&&image.height&&image.pixels.size()==std::uint64_t(image.width)*image.height*4,name+": raster");
        phase="properties";
        auto props=inspect_image_properties(b,{name,"",".wrong","2001-01-01 00:00:00","2002-01-01 00:00:00",b.size()},image.width,image.height);
        std::map<std::string,std::string> rows;std::string copy;int lastGroup=-1;unsigned cameraRows=0;
        for(const auto& section:props.sections()){
            int group=static_cast<int>(section.group);
            require(group>lastGroup&&!section.rows.empty(),name+": group order");
            lastGroup=group;if(section.group==PropertyGroup::camera)cameraRows=static_cast<unsigned>(section.rows.size());if(!copy.empty())copy+="\r\n";copy+=section.label+"\r\n";
            unsigned previous=0;bool first=true;
            for(const auto& row:section.rows){
                auto field=static_cast<unsigned>(row.field);
                require(first||field>previous,name+": row order");first=false;previous=field;
                require(!row.value.empty()&&rows.emplace(row.label,row.value).second,name+": empty or duplicate field");
                copy+=row.label+": "+row.value+"\r\n";
            }
        }
        require(copy==props.copy_all(),name+": Copy All");
        require(rows.at("File name")==name&&rows.at("Exact bytes")==std::to_string(b.size())&&rows.at("Extension")==".wrong",name+": file properties");
        require(rows.at("File created")=="2001-01-01 00:00:00"&&rows.at("File modified")=="2002-01-01 00:00:00",name+": distinct filesystem dates");
        phase="expectations";
        for(const auto& [label,want]:expected){
            auto got=rows.find(label);
            auto actual=label=="@camera_rows"?std::to_string(cameraRows):got==rows.end()?"@absent":got->second;
            ++checks;
            if(actual!=want){
                ++failedChecks;
                std::cerr<<name<<": "<<label<<" expected ["<<want<<"] got ["<<actual<<"]\n";
            }
        }
        if(expected.contains("@camera_rows")&&expected.at("@camera_rows")=="0")
            require(lastGroup==1,name+": unexpected camera section");
        phase="source integrity";
        require(read(path)==b,name+": source bytes changed");
        if(previousFailures==failedChecks){
            ++passedFixtures;
            std::cout<<name<<": "<<expected.size()<<" exact property expectations PASS"<<std::endl;
        }else{
            ++failedFixtures;
            std::cerr<<name<<": FAIL; actual rows:\n"<<copy<<std::endl;
        }
        }catch(const std::exception& e){
            ++failedFixtures;
            std::cerr<<name<<": FAIL at "<<phase<<": "<<e.what()<<std::endl;
        }
    }
    const bool ok=failedFixtures==0&&failedChecks==0&&passedFixtures==expectations.size();
    std::cout<<"Independent properties matrix: "<<passedFixtures<<"/"<<expectations.size()
             <<" fixtures, "<<(checks-failedChecks)<<"/"<<checks<<" reached expectations, "
             <<failedFixtures<<" failed fixtures, "<<failedChecks<<" mismatches "<<(ok?"PASS":"FAIL")<<std::endl;
    return ok?0:1;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
