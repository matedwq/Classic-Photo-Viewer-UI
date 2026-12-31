// Character codes, CIDs and Unicode scalars occupy separate namespaces.
// Read only declarative CMap records. A leading zero is significant.
struct CharacterMap {
    struct Range { U bytes, first, last; };
    struct Text { U first{}; Str utf8; };
    std::vector<Range> codes;
    std::map<uint64_t,U> cid;
    std::map<uint64_t,Text> unicode;
    bool identity{};
    static uint64_t key(U length, U code) { return (uint64_t(length)<<32) | code; }
    static void append(Str &s, U c) {
        if (c > 0x10ffff || (c>=0xd800 && c<=0xdfff) || c<32) c=0xfffd;
        if (c<128) { s+=char(c); return; }
        if (c<2048) s+=char(192|(c>>6));
        else {
            if (c<=65535) s+=char(224|(c>>12));
            else {
                s+=char(240|(c>>18));
                s+=char(128|((c>>12)&63));
            }
            s+=char(128|((c>>6)&63));
        }
        s+=char(128|(c&63));
    }
    static Text decode(S s) {
        check(!s.empty() && s.size()<=64 && !(s.size()%2));
        Text t;
        while (!s.empty()) {
            U c=be(bytes(s),0,2);
            s.remove_prefix(2);
            if (c>=0xd800 && c<=0xdbff && !s.empty()) {
                U lo=be(bytes(s),0,2);
                if (lo>=0xdc00 && lo<=0xdfff) {
                    c=65536+((c-0xd800)<<10)+lo-0xdc00;
                    s.remove_prefix(2);
                }
            }
            if (t.utf8.empty()) t.first=c;
            append(t.utf8,c);
        }
        return t;
    }
    static Str literal(S word) {
        check(word.starts_with('<') && word.size()<=256);
        return textString(word);
    }
    void read(S input, size_t &budget) {
        check(input.size()<= (16u<<20));
        S previous;
        while (!input.empty()) {
            S op=token(input);
            if (op=="usecmap" && previous=="/Identity-H") identity=true;
            bool space=op=="begincodespacerange", ids=op=="begincidrange" || op=="begincidchar";
            if (!space && !ids && op!="beginbfchar" && op!="beginbfrange") {
                previous=op;
                continue;
            }
            U n=integer(previous);
            check(n<=65536);
            for (U k=0;k<n;++k) {
                auto a=literal(token(input)), b=op.ends_with("range")?literal(token(input)):a;
                U length=U(a.size());
                check(length && length<=4 && b.size()==length);
                U lo=be(bytes(a),0,length), hi=be(bytes(b),0,length);
                check(lo<=hi);
                if (space) {
                    check(codes.size()<128);
                    codes.push_back({length,lo,hi});
                    continue;
                }
                check(hi-lo<65536 && cid.size()+unicode.size()+hi-lo<65536);
                charge(budget,160ull*(hi-lo+1));
                auto dst=token(input);
                auto list=array(dst);
                Str s;
                if (!ids && !dst.starts_with('[')) s=literal(dst);
                for (U i=0;i<=hi-lo;++i) {
                    auto index=key(length,lo+i);
                    if (ids) {
                        U first=integer(dst);
                        check(first<=65535-i);
                        cid[index]=first+i;
                    } else if (dst.starts_with('[')) {
                        unicode[index]=decode(literal(token(list)));
                    } else {
                        unicode[index]=decode(s);
                        for (auto p=s.rbegin();p!=s.rend();++p) {
                            *p=char(uint8_t(*p)+1);
                            if (*p) break;
                        }
                    }
                }
            }
            previous={};
        }
    }
    U length(S text, U fallback) const {
        U code=0;
        for (U n=1;n<=4 && n<=text.size();++n) {
            code=256*code+uint8_t(text[n-1]);
            for (auto r:codes)
                if (n==r.bytes && code>=r.first && code<=r.last) return n;
            auto index=key(n,code);
            if (codes.empty() && (cid.contains(index)||unicode.contains(index))) return n;
        }
        return fallback;
    }
};
// PDF Differences use glyph names, not Unicode. Decode PDF name escapes
// first and ignore alternate glyph suffixes only after the name is decoded.
static U namedGlyph(S s) {
    static constexpr S punctuation[]={
        "space","exclam","quotedbl","numbersign","dollar","percent","ampersand","quotesingle",
        "parenleft","parenright","asterisk","plus","comma","hyphen","period","slash",
        "zero","one","two","three","four","five","six","seven","eight","nine",
        "colon","semicolon","less","equal","greater","question","at"};
    static constexpr S latin[]={
        "Agrave","Aacute","Acircumflex","Atilde","Adieresis","Aring","AE","Ccedilla",
        "Egrave","Eacute","Ecircumflex","Edieresis","Igrave","Iacute","Icircumflex","Idieresis",
        "Eth","Ntilde","Ograve","Oacute","Ocircumflex","Otilde","Odieresis","multiply",
        "Oslash","Ugrave","Uacute","Ucircumflex","Udieresis","Yacute","Thorn","germandbls",
        "agrave","aacute","acircumflex","atilde","adieresis","aring","ae","ccedilla",
        "egrave","eacute","ecircumflex","edieresis","igrave","iacute","icircumflex","idieresis",
        "eth","ntilde","ograve","oacute","ocircumflex","otilde","odieresis","divide",
        "oslash","ugrave","uacute","ucircumflex","udieresis","yacute","thorn","ydieresis"};
    static constexpr S russian[]={
        "A","Be","Ve","Ge","De","Ie","Zhe","Ze","Ii","Iishort","Ka","El","Em","En","O","Pe",
        "Er","Es","Te","U","Ef","Ha","Tse","Che","Sha","Shcha","Hardsign","Yeru","Softsign","E","Yu","Ya","Io"};
    static constexpr std::pair<S,U> other[]={
        {"minus",8722},{"endash",8211},{"emdash",8212},{"bullet",8226},{"ellipsis",8230},
        {"guillemotleft",171},{"guillemotright",187},{"quoteleft",8216},{"quoteright",8217},
        {"quotedblleft",8220},{"quotedblright",8221},{"quotedblbase",8222},{"quotesinglbase",8218},
        {"bracketleft",91},{"backslash",92},{"bracketright",93},{"asciicircum",94},{"underscore",95},
        {"grave",96},{"braceleft",123},{"bar",124},{"braceright",125},{"asciitilde",126},
        {"copyright",169},{"registered",174},{"degree",176},{"plusminus",177},{"paragraph",182},
        {"section",167},{"Euro",8364},{"fi",64257},{"fl",64258},{"numero",8470},{"nonbreakingspace",160},
        {"ff",64256},{"ffi",64259},{"ffl",64260},{"f_f",64256},{"f_i",64257},{"f_l",64258},
        {"f_f_i",64259},{"f_f_l",64260},{"dagger",8224},{"daggerdbl",8225},{"perthousand",8240},
        {"trademark",8482},{"guilsinglleft",8249},{"guilsinglright",8250},{"fraction",8260},
        {"OE",338},{"oe",339},{"Lslash",321},{"lslash",322},{"Scaron",352},{"scaron",353},
        {"Zcaron",381},{"zcaron",382},{"Ydieresis",376},{"dotlessi",305},{"florin",402},
        {"Gheupturncyrillic",1168},{"gheupturncyrillic",1169},{"Ushortcyrillic",1038},{"ushortcyrillic",1118},
        {"Eukrainiancyrillic",1028},
        {"eukrainiancyrillic",1108},{"Icyrillic",1030},{"icyrillic",1110},{"Yicyrillic",1031},{"yicyrillic",1111}};
    static constexpr S greek[]={"Alpha","Beta","Gamma","Deltagreek","Epsilon","Zeta","Eta","Theta",
        "Iota","Kappa","Lambda","Mu","Nu","Xi","Omicron","Pi","Rho","","Sigma","Tau",
        "Upsilon","Phi","Chi","Psi","Omegagreek"};
    for(U i=0;i<std::size(greek);++i)if(!greek[i].empty()&&s==greek[i])return 0x391+i;
    static constexpr S small[]={"alpha","beta","gamma","delta","epsilon","zeta","eta","theta",
        "iota","kappa","lambda","mugreek","nu","xi","omicron","pi","rho","sigma1","sigma",
        "tau","upsilon","phi","chi","psi","omega"};
    for(U i=0;i<std::size(small);++i)if(s==small[i])return 0x3b1+i;
    if(s.empty() || s.size()>24)return 0;
    for(auto [name,ch]:other)if(s==name)return ch;
    // Short Cyrillic glyph names also occur in older Type 1 encodings.
    if(s.ends_with("-cy")||s.ends_with("cyrillic")){
        s.remove_suffix(s.ends_with("-cy")?3:8);
        if(s.empty())return 0;
        if(s=="I"||s=="i")return s=="I"?0x418:0x438;
        if(s=="Ereversed"||s=="ereversed")return s.front()=='E'?0x42d:0x44d;
        if(s=="Ishort"||s=="ishort")return s.front()=='I'?0x419:0x439;
        bool lower=s.front()>='a' && s.front()<='z';
        for(U i=0;i<std::size(russian);++i)
            if(s.front()==russian[i].front()+32*lower && s.substr(1)==russian[i].substr(1))
                return (i==32?0x401:0x410+i)+32*lower+(i==32&&lower?48:0);
    }
    for(U i=0;i<std::size(punctuation);++i)if(s==punctuation[i])return 32+i;
    for(U i=0;i<std::size(latin);++i)if(s==latin[i])return 192+i;
    return 0;
}
struct FontCodes {
    struct Unit { U id, scalar; bool space; };
    const CharacterMap *encoding{}, *toUnicode{};
    bool composite{}, identity{}, win{}, mac{};
    Cyrillic cyrillic{};
    std::map<U,U> differences;
    U simple(U ch) const {
        if (auto i=differences.find(ch);i!=differences.end()) return i->second;
        if(cyrillic!=Cyrillic::none)return cyrillic_byte(cyrillic,ch);
        constexpr U roman[]={
            196,197,199,201,209,214,220,225,224,226,228,227,229,231,233,232,
            234,235,237,236,238,239,241,243,242,244,246,245,250,249,251,252,
            8224,176,162,163,167,8226,182,223,174,169,8482,180,168,8800,198,216,
            8734,177,8804,8805,165,181,8706,8721,8719,960,8747,170,186,937,230,248,
            191,161,172,8730,402,8776,8710,171,187,8230,160,192,195,213,338,339,
            8211,8212,8220,8221,8216,8217,247,9674,255,376,8260,8364,8249,8250,64257,64258,
            8225,183,8218,8222,8240,194,202,193,203,200,205,206,207,204,211,212,
            63743,210,218,219,217,305,710,732,175,728,729,730,184,733,731,711
        };
        if (mac && ch>=128 && ch<256) return roman[ch-128];
        constexpr U high[]={8364,0,8218,402,8222,8230,8224,8225,710,8240,352,8249,338,0,381,0,
                            0,8216,8217,8220,8221,8226,8211,8212,732,8482,353,8250,339,0,382,376};
        return win && ch>=128 && ch<160 ? high[ch-128] : ch;
    }
    std::vector<Unit> units(S text, Str &readable) const {
        std::vector<Unit> result;
        result.reserve(text.size());
        while (!text.empty()) {
            auto *widths=encoding ? encoding : toUnicode;
            U n=!composite ? 1 : !identity && widths ? widths->length(text,2) : 2;
            check(text.size()>=n);
            U code=be(bytes(text),0,n), id=code;
            auto key=CharacterMap::key(n,code);
            if (encoding) {
                auto it=encoding->cid.find(key);
                if (it!=encoding->cid.end()) id=it->second;
                else if (!encoding->identity) id=0;
            }
            auto &u=result.emplace_back(Unit{id,composite?0:simple(code),n==1 && code==32});
            text.remove_prefix(n);
            if (toUnicode) {
                auto it=toUnicode->unicode.find(key);
                if (it!=toUnicode->unicode.end()) {
                    u.scalar=it->second.first;
                    readable+=it->second.utf8;
                    continue;
                }
            }
            CharacterMap::append(readable,u.scalar ? u.scalar : '?');
        }
        return result;
    }
};
