// Seattle FilmWorks 93A contains a standard JPEG. 94A remaps structural
// markers and normally omits the default Huffman tables. Do not substitute
// bytes inside metadata or entropy data. The first image precedes any icon.
void filmWorks(B b,Output &o) {
    const bool mapped=is(b,"SFW94A");
    check(mapped || is(b,"SFW93A") || is(b,"SFW98A"));
    size_t p=6;
    for (;p+4<=b.size() && p<65536;++p)
        if (b[p]==255 && b[p+1]==(mapped?200:216) && b[p+2]==255 &&
            (!mapped || b[p+3]==208)) break;
    check(p+4<=b.size() && p<65536);
    p+=2;
    U w=0,h=0;
    bool tables=false;
    std::vector<byte> stream{255,216};
    for (unsigned n=0;n<256;++n) {
        check(p+4<=b.size() && b[p]==255);
        U code=b[p+1],len=be(b,p+2,2);
        check(len>=2 && len<=b.size()-p-2);
        if (mapped) {
            switch (code) {
            case 0xd0: code=0xe0;break;
            case 0xcb: code=0xdb;break;
            case 0xa0: code=0xc0;break;
            case 0xa4: code=0xc4;break;
            case 0xca: code=0xda;break;
            case 0xfe: break;
            default: check(false);
            }
        }
        if (code==0xc0 || code==0xc1 || code==0xc2) {
            check(!w && len>=8);
            w=be(b,p+7,2);h=be(b,p+5,2);
            if (!o.init("SFW",w,h))return;
        }
        if (code==0xc4) tables=true;
        if (code==0xda && !tables) {
            auto t=jpeg_standard_tables();
            stream.insert(stream.end(),{255,196,byte((t.size()+2)>>8),byte(t.size()+2)});
            stream.insert(stream.end(),t.begin(),t.end());
        }
        stream.insert(stream.end(),{255,byte(code)});
        auto field=slice(b,p+2,len);
        stream.insert(stream.end(),field.begin(),field.end());
        p+=len+2;
        if (code!=0xda)continue;
        check(w && h);
        if (!mapped) {
            stream.insert(stream.end(),b.begin()+p,b.end());
        } else {
            auto end=p;
            while (end+1<b.size() && !(b[end]==255 && b[end+1]==201))++end;
            check(end+1<b.size());
            stream.insert(stream.end(),b.begin()+p,b.begin()+end);
            stream.insert(stream.end(),{255,217});
        }
        o.im=decode_jpeg(stream);
        check(o.im.width==w && o.im.height==h);
        if (mapped) for (U y=0;y<h/2;++y) {
            auto row=o.im.pixels.begin()+4*w*y;
            std::swap_ranges(row,row+4*w,o.im.pixels.begin()+4*w*(h-1-y));
        }
        return;
    }
    check(false);
}

// CAPI Structured Fax Format. Scan records are byte-aligned, least
// significant bit first, without the G3 end-of-line code.
struct FaxPage {
    U width,repeat,lines=0;
    std::vector<B> records;
    Image render(U edge)const {
        Output o{{},{},true,edge};
        o.init("SFF",width,lines*repeat);
        OpaqueRows rows(o);
        rows.start(true);
        U y=0;
        std::vector<byte> packed((width+7)/8);
        for (auto line:records) {
            if (!line.empty()) decode_sff_line(line,width,packed);
            for (U k=0;k<repeat;++k,++y) {
                auto row=rows.line(y);
                std::memset(row,255,4*width);
                if (!line.empty()) for (U x=0;x<width;++x)
                    if (packed[x>>3] & (128>>(x&7))) std::memset(row+4*x,0,3);
                rows.finish(y);
            }
        }
        return std::move(o.im);
    }
};
Scene faxPages(B b) {
    check(b.size()>=20 && b[4]==1);
    size_t p=le(b,10,2);
    check(p>=20);
    std::vector<FaxPage> pages;
    size_t total=0;
    for (;;) {
        check(p+2<=b.size() && b[p]==254);
        U len=b[p+1];
        p+=2;
        if (!len) break;
        auto header=slice(b,p,len);
        p+=len;
        check(len>=16 && header[0]<=1 && !header[1] && !header[2] && pages.size()<1024);
        U w=le(header,4,2);
        check(w && w<=8192);
        FaxPage page{w,header[0]?1u:2u,0,{}};
        while (p<b.size() && b[p]!=254) {
            U n=b[p++],count=1;
            B record;
            if (n==255) {
                check(p<b.size());
                n=b[p++];
                if (n) {check(n<=b.size()-p);p+=n;continue;}
            } else if (n>216) count=n-216;
            else {
                if (!n) {n=le(b,p,2);p+=2;}
                check(n!=0);
                record=slice(b,p,n);
                p+=n;
            }
            total+=count;
            page.lines+=count;
            check(total<=1048576 && page.lines<=65536/page.repeat &&
                  std::uint64_t(page.lines)*page.repeat*w<=67108864);
            page.records.insert(page.records.end(),count,record);
        }
        check(page.lines);
        pages.push_back(std::move(page));
    }
    check(!pages.empty() && (!le(b,8,2) || le(b,8,2)==pages.size()));
    Scene result{{"SFF",pages[0].width,pages[0].lines*pages[0].repeat}};
    result.pages=U(pages.size());
    result.draw=[data=std::move(pages)](U i,U edge){return data.at(i).render(edge);};
    return result;
}
