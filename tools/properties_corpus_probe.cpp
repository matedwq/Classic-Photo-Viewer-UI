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
    require(expectations.size()>=15,"fixture matrix incomplete");
    unsigned checks=0;
    for(const auto& [name,expected]:expectations){
        auto path=dir/name;auto b=read(path);
        auto image=decode_image(b);
        if(has_apng_control(b)){ApngPlayback p(decode_apng(b));image=p.image();}
        require(image.width&&image.height&&image.pixels.size()==std::uint64_t(image.width)*image.height*4,name+": raster");
        auto props=inspect_image_properties(b,{name,"",".wrong","2001-01-01 00:00:00","2002-01-01 00:00:00",b.size()},image.width,image.height);
        std::map<std::string,std::string> rows;std::string copy;int lastGroup=-1;
        for(const auto& section:props.sections()){
            int group=static_cast<int>(section.group);
            require(group>lastGroup&&!section.rows.empty(),name+": group order");
            lastGroup=group;if(!copy.empty())copy+="\r\n";copy+=section.label+"\r\n";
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
        for(const auto& [label,want]:expected){
            auto got=rows.find(label);
            if(want=="@absent")require(got==rows.end(),name+": unexpected "+label);
            else require(got!=rows.end()&&got->second==want,name+": "+label+" expected ["+want+"] got ["+(got==rows.end()?"ABSENT":got->second)+"]");
            ++checks;
        }
        if(expected.contains("Manufacturer")&&expected.at("Manufacturer")=="@absent"&&expected.contains("Capture date")&&expected.at("Capture date")=="@absent")
            require(lastGroup==1,name+": unexpected camera section");
        require(read(path)==b,name+": source bytes changed");
        std::cout<<name<<": "<<expected.size()<<" exact property expectations PASS\n";
    }
    std::cout<<"Independent properties matrix: "<<expectations.size()<<" fixtures / "<<checks<<" expectations PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
