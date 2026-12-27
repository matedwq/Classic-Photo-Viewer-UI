#pragma once
#include "camera_raw.hpp"
#include "cr2.hpp"
#include "dng.hpp"
#include "document_zip.hpp"

namespace cpv::layers {
// EIP describes one original. A settings file, a JPEG or an arbitrary
// first member of a ZIP must never be selected as a camera image.
struct CameraPackage {
    Str member;
    Archive::Item entry{};
    Size offset{};
    std::string extension;
    Bytes inflated;

    explicit CameraPackage(Archive& archive) {
        unsigned manifests=0;
        for(const auto& [name,item]:archive.entries){
            if(!name.starts_with("manifest")||!name.ends_with(".xml"))continue;
            auto version=Str(name).substr(8,name.size()-12);
            if(version.size()>6||version.find_first_not_of("0123456789")!=Str::npos)continue;
            require(++manifests<=16);
            auto data=archive.get(name,65536);
            auto xml=text(data);
            auto first=xml.find("<RawPath>");
            if(first==Str::npos)continue;
            auto last=xml.find("</RawPath>",first);
            require(xml.find("<Manifest>")<first&&last!=Str::npos&&xml.find("</Manifest>",last)!=Str::npos&&
                    xml.find("<RawPath>",first+9)==Str::npos);
            auto path=xml.substr(first+9,last-first-9);
            while(!path.empty()&&path.front()<=32)path.remove_prefix(1);
            while(!path.empty()&&path.back()<=32)path.remove_suffix(1);
            require(!path.empty()&&path.size()<=255&&path.front()!='.'&&path.find_first_of("/\\:<>")==Str::npos&&
                    path.find('\0')==Str::npos&&(member.empty()||member==path));
            auto match=archive.entries.find(path);
            require(match!=archive.entries.end());
            member=match->first;
            entry=match->second;
        }
        if(member.empty())return;
        auto dot=member.rfind('.');
        require(dot!=Str::npos&&dot&&dot+1<member.size());
        extension=member.substr(dot+1);
        for(char& ch:extension)if(ch>='a'&&ch<='z')ch=char(ch-'a'+'A');
        require(!(entry.flags&0x41)&&entry.size>=16&&entry.size<=(256u<<20)&&
                ((!entry.method&&entry.packed==entry.size)||(entry.method==8&&entry.packed&&entry.packed<=(256u<<20))));
        offset=archive.payload(member,entry);
        auto header=archive.read(entry.offset,30);
        require(le(header,6,2)==entry.flags);
        if(!(entry.flags&8)){
            require(le(header,14)==entry.crc);
            require((le(header,18)==entry.packed||le(header,18)==UINT32_MAX)&&
                    (le(header,22)==entry.size||le(header,22)==UINT32_MAX));
        }
    }
    // Some IIQ files keep both the TIFF directory and the preview near
    // EOF. A run of byte-aligned, uncompressed DEFLATE blocks can provide
    // a complete 32 KiB history for the remainder of the member. Only
    // accept an independently decodable suffix ending at the exact ZIP
    // boundary. This shortcut is for thumbnails only.
    static Bytes preview_tail(B data, unsigned limit){
        for(Size start=0;start+32768+10<=data.size();++start){
            if(data[start])continue;
            Size pos=start,history=0;
            unsigned blocks=0;
            while(pos+5<=data.size()&&data[pos]==0&&blocks<8){
                unsigned n=le(data,pos+1,2);
                if(n<4096||n+le(data,pos+3,2)!=65535||pos+5+n>data.size())break;
                pos+=5+n;
                history+=n;
                if(++blocks>=2&&history>=32768)
                    return deflate::inflate_raw_bounded(data.subspan(start),limit);
            }
        }
        return {};
    }
    bool matches(B bytes) const {
        if(extension=="CR2")return has_cr2_signature(bytes);
        if(extension=="DNG")return has_dng_signature(bytes);
        auto kind=camera_signature(bytes);
        return !kind.empty()&&(kind==extension||(extension=="ORI"&&kind=="ORF"));
    }
    B original(Archive& archive) {
        B data;
        require(!archive.input.read);
        data=archive.input.memory.subspan(offset,entry.packed);
        if(entry.method){
            inflated=deflate::inflate_camera_member(data,entry.size);
            data=inflated;
        }
        require(scene::crc(data)==entry.crc&&matches(data));
        return data;
    }
};
} // namespace cpv::layers
