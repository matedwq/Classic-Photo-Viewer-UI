#include "file_dialog_groups.hpp"
#include "format_registry.hpp"
#include "install_associations.hpp"
#include <iostream>
#include <set>
#include <stdexcept>

int main(){
    try{
        using namespace cpv::install;
        // Installation ownership bit positions are stable across upgrades.
        static_assert(cpv::registered_formats[247].extension==L".nd2");
        static_assert(cpv::registered_formats[248].extension==L".arq");
        static_assert(cpv::registered_formats[249].extension==L".svga");
        static_assert(cpv::registered_formats[259].extension==L".riv");
        if(!resolve_associations(true,false,{},{}).all()||resolve_associations(false,true,{},{}).any())
            throw std::runtime_error("unexpected fresh association selection");
        AssociationSet chosen;
        for(std::size_t i=0;i<cpv::registered_formats.size();++i){
            chosen.reset();chosen.set(i);
            if(resolve_associations(true,true,chosen,all_associations())!=chosen||
               resolve_associations(true,false,{},chosen)!=chosen||
               !resolve_associations(true,true,{},chosen).all()||
               resolve_associations(false,true,{},chosen).any()||
               resolve_associations(true,true,AssociationSet{},chosen).any())
                throw std::runtime_error("per-extension install, maintenance or empty selection failed");
        }
        std::set<std::wstring_view> seen;
        for(const auto& item:cpv::registered_formats){
            if(item.extension.size()<2||item.extension.front()!=L'.'||
               item.mime_type.empty()||item.description.empty()||
               !seen.insert(item.extension).second)throw std::runtime_error("invalid/duplicate registration");
            auto upper=std::wstring(item.extension);
            for(auto& c:upper)if(c>=L'a'&&c<=L'z')c-=L'a'-L'A';
            if(!cpv::registered_extension(upper)||!cpv::registered_extension(item.extension))
                throw std::runtime_error("registration/navigation mismatch");
        }
        for(auto ext:{L"",L".",L"jpg",L".jpg.exe",L".svg.exe",L".raw.exe",L".png ",L".png/"})
            if(cpv::registered_extension(ext))throw std::runtime_error("unsupported extension admitted");
        // Every registered suffix must appear in a family. Lottie JSON
        // and compressed NIfTI are explicit picker-only patterns.
        std::set<std::wstring_view> grouped;
        std::wstring_view list(cpv::file_dialog_groups,std::size(cpv::file_dialog_groups));
        while(list.size()>1){
            auto take=[&](){
                const auto n=list.find(L'\0');
                if(!n||n==list.npos)throw std::runtime_error("invalid dialog filter");
                auto item=list.substr(0,n);
                list.remove_prefix(n+1);
                return item;
            };
            (void)take();
            auto values=take();
            if(values==L"*.*")continue;
            while(!values.empty()){
                auto n=values.find(L';');
                auto mask=values.substr(0,n);
                if(!mask.starts_with(L"*."))throw std::runtime_error("invalid wildcard");
                grouped.insert(mask.substr(1));
                if(n==values.npos)break;
                values.remove_prefix(n+1);
            }
        }
        if(!grouped.erase(L".xcf.gz")||!grouped.erase(L".xcf.bz2")||!grouped.erase(L".nii.gz")||!grouped.erase(L".json"))
            throw std::runtime_error("missing compound or generic document wildcard");
        if(grouped!=seen||list.size()!=1||list.front())
            throw std::runtime_error("missing or unregistered family wildcard");
        const auto patterns=cpv::registered_patterns();
        if(patterns!=L"*.bmp;*.jpg;*.jpeg;*.png;*.apng;*.gif;*.webp;*.tif;*.tiff;*.btf;*.tf8;*.bigtiff;*.heic;*.heif;*.avif;*.jxl;*.dng;*.cr2;*.cr3;*.nef;*.nrw;*.arw;*.raf;*.orf;*.rw2;*.pef;*.srw;*.psd;*.psb;*.exr;*.hdr;*.tga;*.dpx;*.cin;*.jp2;*.j2k;*.pcx;*.dcx;*.ico;*.cur;*.icns;*.dds;*.pbm;*.pgm;*.ppm;*.pnm;*.pam;*.pfm;*.qoi;*.ff;*.ras;*.sgi;*.rgb;*.rgba;*.bw;*.dib;*.jfif;*.jpe;*.j2c;*.jpc;*.avis;*.av1;*.obu;*.ivf;*.mrw;*.sr2;*.rwl;*.erf;*.mef;*.3fr;*.svg;*.fits;*.fit;*.fts;*.xbm;*.jxr;*.wdp;*.hdp;*.crw;*.xpm;*.srf;*.x3f;*.svgz;*.jif;*.jfi;*.mpo;*.hif;*.avifs;*.wmf;*.emf;*.ani;*.mng;*.jng;*.lottie;*.tgs;*.ori;*.raw;*.kdc;*.dcr;*.fff;*.mos;*.iiq;*.xcf;*.kra;*.ora;*.clip;*.pspimage;*.psp;*.aseprite;*.ase;*.afphoto;*.pdn;*.rgbe;*.xyze;*.aces;*.ktx;*.ktx2;*.astc;*.pvr;*.pkm;*.vtf;*.blp;*.wal;*.wad;*.basis;*.bpg;*.flif;*.jls;*.jpx;*.jpf;*.jpm;*.mj2;*.mjp2;*.jxs;*.wbmp;*.wbm;*.pict;*.pct;*.iff;*.ilbm;*.lbm;*.pcd;*.fpx;*.mac;*.macp;*.otb;*.pdf;*.djvu;*.djv;*.eps;*.epsf;*.ps;*.ai;*.xps;*.oxps;*.cbz;*.cbr;*.dcm;*.dicom;*.ima;*.nii;*.img;*.nrrd;*.mrc;*.mrcs;*.map;*.czi;*.svs;*.lsm;*.geotiff;*.geotif;*.fb2;*.gpr;*.mdc;*.jph;*.jhc;*.wpg;*.cut;*.viff;*.xv;*.fax;*.g3;*.gbr;*.gih;*.pat;*.abr;*.jbg;*.jbig;*.jb2;*.jbig2;*.jps;*.pns;*.insp;*.thm;*.tvg;*.fli;*.flc;*.anim;*.cpt;*.cdr;*.six;*.sixel;*.pic;*.rla;*.rpf;*.vda;*.icb;*.vst;*.dcs;*.drf;*.wmz;*.emz;*.cgm;*.afdesign;*.afpub;*.procreate;*.sai2;*.miff;*.cal;*.cals;*.qtif;*.qti;*.ari;*.sti;*.cam;*.acr;*.pgx;*.sun;*.iw44;*.mdp;*.k25;*.heics;*.heifs;*.qoir;*.sfw;*.sff;*.hpgl;*.plt;*.dxf;*.xisf;*.eip;*.xwd;*.xcfgz;*.xcfbz2;*.sketch;*.pxm;*.pxd;*.nd2;*.arq;*.svga;*.lif;*.ics;*.ids;*.ntf;*.nitf;*.wsq;*.pgf;*.avci;*.avcs;*.riv")
            throw std::runtime_error("qualified file-picker scope changed");
        std::cout<<"Format registry: 260 unique formats, mixed-case navigation and unsupported negatives PASS\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
