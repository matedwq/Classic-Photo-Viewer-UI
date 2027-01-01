// Passive display-list interpreter. No executable procedures, file operators,
// external fonts, actions, annotation scripts, or recursive document loads.
namespace printing {
static bool delimiter(char c) { return space(c) || S("()<>[]{}/%").find(c) != S::npos; }
static S token(S &q, U depth = 0) {
    check(depth < 40);
    trim(q);
    while (q.starts_with('%')) {
        auto n = q.find_first_of("\r\n");
        q.remove_prefix(std::min(n, q.size()));
        trim(q);
    }
    if (q.empty())
        return {};
    auto start = q;
    char c = q.front();
    q.remove_prefix(1);
    if (c == '(') {
        U level = 1;
        while (level) {
            check(!q.empty());
            char k = q[0];
            q.remove_prefix(1);
            if (k == '\\' && !q.empty())
                q.remove_prefix(1);
            else if (k == '(')
                level++;
            else if (k == ')')
                level--;
        }
    } else if (c == '[' || c == '{' || (c == '<' && q.starts_with('<'))) {
        if (c == '<')
            q.remove_prefix(1);
        S end = c == '[' ? "]" : c == '{' ? "}" : ">>";
        while (true) {
            trim(q);
            if (q.starts_with(end)) {
                q.remove_prefix(end.size());
                break;
            }
            check(!token(q, depth + 1).empty());
        }
    } else if (c == '<') {
        auto end = q.find('>');
        check(end != S::npos);
        q.remove_prefix(end + 1);
    } else if (c == '>' && q.starts_with('>'))
        q.remove_prefix(1);
    else if (c == '/' || !delimiter(c)) {
        while (!q.empty() && !delimiter(q.front()))
            q.remove_prefix(1);
    }
    return start.substr(0, start.size() - q.size());
}
static U integer(S k) {
    U n = 0;
    if (k.empty())
        return 0;
    auto r = ::cpv::read_number(k.data(), k.data() + k.size(), n);
    return r.ec == std::errc() && r.ptr == k.data() + k.size() ? n : 0;
}
static S value(S &s) {
    auto t = token(s);
    if (!t.empty() && digit(t.front())) {
        auto q = s;
        trim(q);
        if (!q.empty() && digit(q.front())) {
            token(q);
            trim(q);
            if (q.starts_with('R') && (q.size() == 1 || delimiter(q[1]))) {
                q.remove_prefix(1);
                s = q;
                return S(t.data(), size_t(s.data() - t.data()));
            }
        }
    }
    return t;
}
static S fieldOf(S dict, S key) {
    if (!dict.starts_with("<<") || dict.size() < 4)
        return {};
    dict = dict.substr(2, dict.size() - 4);
    while (!dict.empty()) {
        auto k = token(dict);
        auto v = value(dict);
        if (k == key)
            return v;
    }
    return {};
}
static S array(S v) { return v.size() >= 2 && v.front() == '[' ? v.substr(1, v.size() - 2) : S{}; }
static U ref(S v) { return v.ends_with('R') ? integer(token(v)) : 0; }
static S content(S v) { return v.size() >= 2 ? v.substr(1, v.size() - 2) : S{}; }
static int hex(char x) {
    x = lower(x);
    return digit(x) ? x - '0' : (x >= 'a' && x <= 'f') ? x - 'a' + 10 : -1;
}
// PDF names may escape any byte as # followed by two hex digits.
static bool nameIs(S name, S expected) {
    if (name == expected) return true;
    for (char c : expected) {
        if (name.empty()) return false;
        if (name.front() == '#' && name.size() >= 3) {
            int a = hex(name[1]), b = hex(name[2]);
            if (a < 0 || b < 0 || a * 16 + b != uint8_t(c)) return false;
            name.remove_prefix(3);
        } else {
            if (name.front() != c) return false;
            name.remove_prefix(1);
        }
    }
    return name.empty();
}
static Str textString(S word) {
    auto s = content(word);
    Str result;
    if (word.starts_with('<')) {
        int n = -1;
        for (auto c : s) {
            auto h = hex(c);
            if (h < 0)
                continue;
            if (n < 0)
                n = h;
            else {
                result += char(n * 16 + h);
                n = -1;
            }
        }
        if (n>=0) result+=char(n*16);
    } else
        while (!s.empty()) {
            char c = s.front();
            s.remove_prefix(1);
            if (c == '\\' && !s.empty()) {
                c = s.front();
                s.remove_prefix(1);
                if (c >= '0' && c <= '7') {
                    U x = c - '0';
                    for (int i = 0; i < 2 && !s.empty() && s[0] >= '0' && s[0] <= '7'; i++) {
                        x = x * 8 + s[0] - '0';
                        s.remove_prefix(1);
                    }
                    c = char(x);
                } else if (c == 'r')
                    c = '\r';
                else if (c == 'n')
                    c = '\n';
                else if (c == 't')
                    c = '\t';
                else if (c == 'f')
                    c = '\f';
                else if (c == 'b')
                    c = '\b';
                else if (c == '\r' || c == '\n') {
                    if (c == '\r' && s.starts_with('\n'))
                        s.remove_prefix(1);
                    continue;
                }
            }
            result += c;
        }
    return result;
}
#include "document_cff.inc"
#include "document_aes.inc"
// ISO 32000, 7.6. Standard security handler R=3 and R=6. Only the
// ordinary reader's empty user password is supported. No owner access,
// password prompts, editing, exporting or changes to document permissions.
struct ReadAccess {
    Bytes key;
    std::optional<pdf_access::Cipher> aes;
    bool metadata=true;
    static Bytes digest(B input) {
        ChecksumStream sums;
        sums.update(input);
        auto md = sums.digest().md5;
        Bytes result(16);
        for (size_t i=0; i<16; ++i)
            result[i]=uint8_t(hex(md[2*i])*16+hex(md[2*i+1]));
        return result;
    }
    static void transform(Bytes &v, B k) {
        check(k.size()==16);
        std::array<uint8_t,256> state;
        std::iota(state.begin(),state.end(),0);
        U j=0;
        for (U i=0; i<256; ++i) {
            j=(j+state[i]+k[i%16])&255;
            std::swap(state[i],state[j]);
        }
        U i=0;
        j=0;
        for (auto &b:v) {
            i=(i+1)&255;
            j=(j+state[i])&255;
            std::swap(state[i],state[j]);
            b^=state[(state[i]+state[j])&255];
        }
    }
    void authenticate(S d,S identifier) {
        check(fieldOf(d,"/Filter")=="/Standard");
        auto owner=textString(fieldOf(d,"/O")), user=textString(fieldOf(d,"/U"));
        auto id=textString(identifier);
        auto permission=fieldOf(d,"/P");
        check(!permission.empty());
        int32_t flags{};
        auto parse=::cpv::read_number(permission.data(),permission.data()+permission.size(),flags);
        check(parse.ec==std::errc() && parse.ptr==permission.data()+permission.size());
        if(fieldOf(d,"/V")=="5" && fieldOf(d,"/R")=="6") {
            auto option=fieldOf(d,"/EncryptMetadata");
            check(owner.size()==48 && (option.empty() || option=="true" || option=="false"));
            metadata=option!="false";
            aes.emplace(pdf_access::standard(d,user,flags,metadata));
            return;
        }
        check(fieldOf(d,"/V")=="2" && fieldOf(d,"/R")=="3" && fieldOf(d,"/Length")=="128" &&
              fieldOf(d,"/CF").empty() && owner.size()==32 && user.size()==32 && !id.empty() && id.size()<=128);
        static constexpr uint8_t padding[]{
            0x28,0xbf,0x4e,0x5e,0x4e,0x75,0x8a,0x41,0x64,0,0x4e,0x56,0xff,0xfa,1,8,
            0x2e,0x2e,0,0xb6,0xd0,0x68,0x3e,0x80,0x2f,0xc,0xa9,0xfe,0x64,0x53,0x69,0x7a};
        Bytes input(std::begin(padding),std::end(padding));
        input.insert(input.end(),owner.begin(),owner.end());
        for (U i=0;i<4;++i) input.push_back(uint8_t(U(flags)>>(8*i)));
        input.insert(input.end(),id.begin(),id.end());
        auto candidate=digest(input);
        for (U i=0;i<50;++i) candidate=digest(candidate);
        input.resize(32);
        input.insert(input.end(),id.begin(),id.end());
        auto expected=digest(input);
        for (U i=0;i<20;++i) {
            auto round=candidate;
            for (auto &x:round) x^=uint8_t(i);
            transform(expected,round);
        }
        U mismatch=0;
        for (size_t i=0;i<16;++i) mismatch|=expected[i]^uint8_t(user[i]);
        check(!mismatch);
        key=std::move(candidate);
    }
    void read(Bytes &stream,U number,U generation) const {
        if(aes){ aes->stream(stream); return; }
        auto data=key;
        for (U i=0;i<3;++i) data.push_back(uint8_t(number>>(8*i)));
        data.push_back(uint8_t(generation));
        data.push_back(uint8_t(generation>>8));
        transform(stream,digest(data));
    }
};
struct Object {
    S dict;
    B stream;
    U number{},generation{};
    const ReadAccess *reader{};
    B plain(Bytes &buffer) const {
        if (!reader || stream.empty())
            return stream;
        buffer.assign(stream.begin(),stream.end());
        reader->read(buffer,number,generation);
        return buffer;
    }
};
struct Sheet {
    S resources{}, body{}, annotations{};
    double l = 0, b = 0, w = 612, h = 792;
    U turn = 0;
    bool missing{};
    double units=1;
    std::array<double,4> media{0,0,612,792},crop{};
    bool hasMedia=false,hasCrop=false;
};
struct File {
    ReadAccess reader;
    std::map<U, Object> objects;
    std::vector<Bytes> storage;
    std::vector<Sheet> pages;
    size_t left = 64u << 20;
    U visits=0;
    S get(S x) const {
        auto id = ref(x);
        if (!id)
            return x;
        auto it = objects.find(id);
        return it == objects.end() ? S{} : it->second.dict;
    }
    void page(S node, Sheet sheet, U depth, std::set<U> &seen) {
        check(depth < 32 && ++visits<=16384 && pages.size()<4096);
        // A page may be referenced twice. Only an ancestor constitutes
        // a cycle. Keep a separate work bound on repeated subtrees.
        U id=ref(node);
        if(id && !seen.insert(id).second)return;
        S d = get(node);
        if ((d.empty() || d=="null") && depth) {
            if(id)seen.erase(id);
            sheet.missing=true;
            pages.push_back(sheet);
            return;
        }
        check(!d.empty());
        charge(left, d.size());
        auto res = fieldOf(d, "/Resources");
        if (!res.empty())
            sheet.resources = get(res);
        // A child's MediaBox must not discard an inherited CropBox.
        // Keep the two rectangles independent until resolving this page.
        auto inherit=[&](S key,auto& box,bool& present) {
            auto v=values(array(get(fieldOf(d,key))));
            if(v.size()!=4||v[0]==v[2]||v[1]==v[3])return;
            box={std::min(v[0],v[2]),std::min(v[1],v[3]),std::max(v[0],v[2]),std::max(v[1],v[3])};
            present=true;
        };
        inherit("/MediaBox",sheet.media,sheet.hasMedia);
        inherit("/CropBox",sheet.crop,sheet.hasCrop);
        auto box=sheet.hasCrop?sheet.crop:sheet.media;
        if(sheet.hasCrop&&sheet.hasMedia) {
            for(U i:{0u,1u}){
                box[i]=std::max(box[i],sheet.media[i]);
                box[i+2]=std::min(box[i+2],sheet.media[i+2]);
            }
            if(box[0]>=box[2]||box[1]>=box[3])box=sheet.media;
        }
        sheet.l=box[0];sheet.b=box[1];sheet.w=box[2]-box[0];sheet.h=box[3]-box[1];
        auto units=num(get(fieldOf(d,"/UserUnit")),1);
        sheet.units=units>0&&units<=75000?units:1;
        auto rot = get(fieldOf(d, "/Rotate"));
        if (!rot.empty())
            sheet.turn = U((int(std::fmod(num(rot),360.)) / 90 % 4 + 4) % 4);
        auto children=get(fieldOf(d,"/Kids"));
        auto kids=array(children);
        if(children.starts_with('[')){
            while (true) {
                auto t = value(kids);
                if (t.empty())
                    break;
                page(t, sheet, depth + 1, seen);
            }
        } else {
            sheet.body = fieldOf(d, "/Contents");
            if(sheet.body=="null")sheet.body={};
            sheet.annotations = fieldOf(d, "/Annots");
            pages.push_back(sheet);
        }
        if(id)seen.erase(id);
    }
    static Bytes data(const Object &o, size_t &budget, bool imageStream = false) {
        auto filters = fieldOf(o.dict, "/Filter");
        if (filters.starts_with('['))
            filters = array(filters);
        charge(budget, o.dict.size());
        charge(budget, o.stream.size());
        Bytes buffer;
        B src = o.plain(buffer);
        if (filters.empty()) {
            if (o.reader)
                return buffer;
            return {src.begin(),src.end()};
        }
        Bytes storage;
        auto parms=fieldOf(o.dict,"/DecodeParms");
        auto list=array(parms);
        bool ascii85=false;
        for (U depth = 0;; depth++) {
            auto filter = token(filters);
            if (filter.empty())
                break;
            check(depth < 4);
            auto params=parms.starts_with('[')?value(list):parms;
            if (imageStream && (filter == "/DCTDecode" || filter == "/DCT" ||
                                filter == "/JBIG2Decode" || filter == "/JPXDecode" || filter == "/CCITTFaxDecode" || filter == "/CCF")) {
                trim(filters);
                check(filters.empty());
                if (depth)
                    return storage;
                return {src.begin(), src.end()};
            }
            Bytes next;
            size_t limit = std::min<size_t>(budget, 32u << 20);
            auto put = [&](U byte) {
                check(next.size() < limit);
                next.push_back(uint8_t(byte));
            };
            if (filter == "/FlateDecode" || filter == "/Fl")
                next = deflate::inflate_pdf_stream(src, limit, ascii85);
            else if (filter == "/LZWDecode" || filter == "/LZW") {
                auto early=fieldOf(params,"/EarlyChange");
                check(early.empty() || early=="0" || early=="1");
                next=decode_pdf_lzw(src,limit,early!="0");
            } else if (filter == "/ASCIIHexDecode" || filter == "/AHx") {
                int hi = -1;
                for (char c : view(src)) {
                    if (space(c))
                        continue;
                    if (c == '>')
                        break;
                    int v = hex(c);
                    check(v >= 0);
                    if (hi < 0)
                        hi = v;
                    else {
                        put(16 * hi + v);
                        hi = -1;
                    }
                }
                if (hi >= 0)
                    put(16 * hi);
            } else if (filter == "/ASCII85Decode" || filter == "/A85") {
                uint64_t block = 0;
                U n = 0;
                auto emit = [&] {
                    check(n > 1);
                    for (U k = n; k < 5; ++k)
                        block = block * 85 + 84;
                    check(block <= UINT32_MAX);
                    for (U k = 0; k < n - 1; ++k)
                        put(U(block >> (24 - k * 8)));
                    block = 0;
                    n = 0;
                };
                for (char c : view(src)) {
                    if (space(c))
                        continue;
                    if (c == '~')
                        break;
                    if (c == 'z') {
                        check(!n);
                        n = 5;
                        emit();
                        continue;
                    }
                    check(c >= '!' && c <= 'u');
                    block = block * 85 + U(c - '!');
                    if (++n == 5)
                        emit();
                }
                if (n)
                    emit();
            } else if (filter == "/RunLengthDecode" || filter == "/RL") {
                size_t p = 0;
                while (p < src.size()) {
                    U cmd = src[p++];
                    if (cmd == 128)
                        break;
                    if (cmd < 128) {
                        for (auto v : slice(src, p, cmd + 1))
                            put(v);
                        p += cmd + 1;
                    } else {
                        check(p < src.size());
                        for (U i = 0; i < 257 - cmd; i++)
                            put(src[p]);
                        ++p;
                    }
                }
            } else
                check(false);
            ascii85=filter=="/ASCII85Decode" || filter=="/A85";
            charge(budget, next.size());
            storage = std::move(next);
            src = storage;
        }
        return storage;
    }
    explicit File(S s) {
        S security, identifier;
        // Incremental saves may leave an older, lower-numbered catalog
        // in the file. Prefer the active trailer over map iteration order.
        U root=0;
        auto access=[&](S dictionary){
            auto key=fieldOf(dictionary,"/Encrypt");
            if(key.empty())return;
            check(ref(key)||key.starts_with("<<"));
            auto ids=array(fieldOf(dictionary,"/ID"));
            auto first=token(ids);
            if(!first.empty()&&identifier.empty())identifier=first;
            if(security.empty())security=key;
        };
        if(auto pos=s.rfind("trailer");pos!=S::npos){
            auto tail=s.substr(pos+7);
            S trailer;
            try{trailer=token(tail);root=ref(fieldOf(trailer,"/Root"));}
            catch(const std::runtime_error&){ /* damaged trailer */ }
            access(trailer);
        }
        // A linearized file may have the ID in an earlier trailer.
        // /EncryptMetadata is a separate key in the security dictionary.
        bool protectedFile=false;
        for(size_t i=0;(i=s.find("/Encrypt",i))!=S::npos;){
            const auto pos=i;
            i+=8;
            if(i<s.size()&&!delimiter(s[i]))continue;
            protectedFile=true;
            if(security.empty()||identifier.empty()){
                if(auto offset=s.rfind("trailer",pos);offset!=S::npos){
                    auto tail=s.substr(offset+7);
                    access(token(tail));
                }
            }
            break;
        }
        std::vector<U> packed;
        std::map<U, B> indirect;
        while (!s.empty()) {
            auto k = s.find_first_of("0123456789");
            if (k == S::npos)
                break;
            s.remove_prefix(k);
            auto a = s;
            U id = integer(token(a));
            s = a;
            trim(a);
            if (!id || a.empty() || !digit(a[0]))
                continue;
            auto generation=integer(token(a));
            trim(a);
            if (!a.starts_with("obj") || a.size() < 4 || !delimiter(a[3]))
                continue;
            a.remove_prefix(3);
            auto t = token(a);
            check(t.size() <= 8u << 20 && objects.size() < 65536);
            trim(a);
            Object o{t, {},id,generation};
            if (a.starts_with("stream")) {
                a.remove_prefix(6);
                if (a.starts_with('\r'))
                    a.remove_prefix(1);
                if (a.starts_with('\n'))
                    a.remove_prefix(1);
                auto length = integer(fieldOf(t, "/Length"));
                size_t n = length;
                S tail=a.substr(std::min(n,a.size()));
                trim(tail);
                if (n > a.size() || !tail.starts_with("endstream")) {
                    n = a.find("endstream");
                    if (n != S::npos && ref(fieldOf(t, "/Length")))
                        indirect[id] = bytes(a.substr(0, n));
                    check(n != S::npos);
                    if (n && a[n - 1] == '\n')
                        n--;
                    if (n && a[n - 1] == '\r')
                        n--;
                }
                o.stream = bytes(a.substr(0, n));
                a.remove_prefix(n);
                trim(a);
                check(a.starts_with("endstream"));
                a.remove_prefix(9);
                if (fieldOf(t, "/Type") == "/ObjStm")
                    packed.push_back(id);
            }
            if(fieldOf(t,"/Type")=="/XRef"){
                if(!root)root=ref(fieldOf(t,"/Root"));
                access(t);
            }
            objects[id] = o;
            s = a;
        }
        // A binary stream ending in CR followed by the LF delimiter is
        // indistinguishable from CRLF until the indirect length is known.
        for (auto [id, raw] : indirect) {
            auto &obj = objects.at(id);
            if (raw.data() != obj.stream.data())
                continue;
            size_t count = integer(get(fieldOf(obj.dict, "/Length")));
            if (count <= raw.size() && raw.size() - count <= 2) {
                S suffix = view(raw.subspan(count));
                if (suffix.empty() || suffix == "\r" || suffix == "\n" || suffix == "\r\n")
                    obj.stream = raw.first(count);
            }
        }
        if (protectedFile||!security.empty()) {
            check(!security.empty()&&!identifier.empty());
            reader.authenticate(get(security),identifier);
            // Defer stream reads until the page actually uses the object.
            // XRef streams and the security dictionary are always plaintext.
            for (auto &[id,o] : objects)
                if (id!=ref(security) && !o.stream.empty() && fieldOf(o.dict,"/Type")!="/XRef" &&
                    (reader.metadata || fieldOf(o.dict,"/Type")!="/Metadata"))
                    o.reader=&reader;
        }
        for (U id : packed) {
            auto o = objects.at(id);
            auto count = integer(fieldOf(o.dict, "/N")), first = integer(fieldOf(o.dict, "/First"));
            check(count <= 8192 && objects.size() + count < 65536);
            storage.push_back(data(o, left));
            S raw = view(storage.back());
            check(first <= raw.size());
            auto hdr = raw.substr(0, first);
            raw.remove_prefix(first);
            for (U j = 0; j < count; j++) {
                auto key = integer(token(hdr));
                auto off = integer(token(hdr));
                check(key && off < raw.size());
                auto part = raw.substr(off);
                auto v = token(part);
                charge(left, v.size());
                objects.try_emplace(key, Object{v, {}});
            }
        }
        std::set<U> visited;
        if(root && objects.contains(root)){
            auto d=objects.at(root).dict;
            auto pagesRef=fieldOf(d,"/Pages");
            if(fieldOf(d,"/Type")=="/Catalog" && !get(pagesRef).empty())
                page(pagesRef,{},0,visited);
        }
        if(pages.empty())for (auto &[id, o] : objects)
            if (fieldOf(o.dict, "/Type") == "/Catalog" && !fieldOf(o.dict, "/Pages").empty()) {
                page(fieldOf(o.dict, "/Pages"), {}, 0, visited);
                break;
            }
        if (pages.empty())
            for (auto &[id, o] : objects)
                if (fieldOf(o.dict, "/Type") == "/Page")
                    page(o.dict, {}, 0, visited);
        check(!pages.empty());
    }
};
#include "document_color.inc"
static Str cmyk(double c, double m, double y, double k) {
    return hexColor((1 - c) * (1 - k), (1 - m) * (1 - k), (1 - y) * (1 - k));
}
struct State {
    Matrix m;
    Str fill = "black", stroke = "black";
    double width = 1, font = 12, leading = 0;
    Matrix text, line;
    double ca = 1, CA = 1, charSpace = 0, wordSpace = 0, textScale = 1, rise = 0;
    U mode = 0;
    S fontKey;
    U clipDepth = 0, mask = 0;
    Str dash;
    U spot = 0, strokeSpot = 0;
};
#include "document_cmap.inc"
#include "document_sans.inc"
struct Paint {
    Page &page;
    const File *file;
    // Outlined text has up to six operands per curve. Bound tokenization
    // separately so coordinates cannot exhaust the operator budget.
    size_t budget = 64u << 20, steps = 400000, tokens = 1200000;
    std::map<U, std::shared_ptr<OutlineFont>> fonts;
    std::map<std::pair<U, S>, std::shared_ptr<CompactFont>> compact;
    std::map<std::pair<U, U>, U> outlines;
    std::map<U, Bytes> tints;
    std::map<U, Bytes> gidMaps;
    std::map<U, U> stencils;
    U gradients{}, masks{};
    // A PDF image may use a colour-space name local to a Form. Only
    // share the decoded pixels for placements with the same resources.
    std::map<std::pair<U,S>,U> images;
    void beginMask(U id){
        if(id)page.add("<g mask=\"url(#pdfMask"+std::to_string(id)+")\">");
    }
    void endMask(U id){if(id)page.add("</g>");}
    U softMask(S params,S resources,const State& parent,U depth){
        if(!page.detailed||depth>=8||masks>=64)return 0;
        auto kind=fieldOf(params,"/S");
        if(kind!="/Alpha"&&kind!="/Luminosity")return 0;
        auto key=ref(fieldOf(params,"/G"));
        auto it=file->objects.find(key);
        if(!key||it==file->objects.end())return 0;
        const auto& form=it->second;
        if(form.stream.empty()||fieldOf(form.dict,"/Subtype")!="/Form")return 0;
        auto box=values(array(file->get(fieldOf(form.dict,"/BBox"))));
        if(box.size()!=4||box[0]>=box[2]||box[1]>=box[3])return 0;
        auto transfer=file->get(fieldOf(params,"/TR"));
        if(!transfer.empty()&&transfer!="/Identity")return 0;
        auto mat=file->get(fieldOf(form.dict,"/Matrix"));
        State state{};
        state.m=parent.m;
        if(!mat.empty())state.m=state.m*matrix(array(mat));
        auto child=file->get(fieldOf(form.dict,"/Resources"));
        auto data=File::data(form,budget);
        auto id=++masks;
        auto rect="M"+fmt(box[0])+" "+fmt(box[1])+"H"+fmt(box[2])+"V"+fmt(box[3])+"H"+fmt(box[0])+"Z";
        // Store the mask in the coordinate system at gs, even if later
        // marks change the CTM. An empty mask is not a page painting.
        bool painted=page.painted;
        auto clip=page.clip(rect,state.m,false);
        page.add("<defs><mask id=\"pdfMask"+std::to_string(id)+"\" mask-type=\""+
                 (kind=="/Alpha"?"alpha":"luminance")+"\" maskUnits=\"userSpaceOnUse\" x=\"0\" y=\"0\" width=\""+
                 fmt(page.w)+"\" height=\""+fmt(page.h)+"\">"+clip);
        paint(view(data),child.empty()?resources:child,state,depth+1);
        page.add("</g></mask></defs>");
        page.painted=painted;
        return id;
    }
    struct Widths {
        double fallback = 1;
        std::map<U, double> entries;
        Widths(S list, S dw, size_t &budget) {
            charge(budget, list.size());
            fallback = num(dw,1000) / 1000;
            auto add = [&](U cid, double w) {
                check(cid <= 65535 && entries.size() < 65536);
                charge(budget, 48);
                entries[cid] = w / 1000;
            };
            while (true) {
                S item = token(list);
                if (item.empty()) break;
                U first = integer(item);
                S next = token(list);
                if (next.starts_with('[')) {
                    auto group = array(next);
                    for (;;) {
                        S w = token(group);
                        if (w.empty()) break;
                        add(first++, num(w));
                    }
                } else {
                    U last = integer(next);
                    check(!next.empty() && last >= first && last <= 65535);
                    double width = num(token(list));
                    for (;first <= last; ++first) add(first, width);
                }
            }
        }
        double width(U code) const {
            auto i = entries.find(code);
            return i == entries.end() ? fallback : i->second;
        }
    };
    std::map<S, Widths> cidWidths;
    U separation(S res, S name) {
        if (!file)
            return 0;
        charge(budget, res.size());
        auto spaces = file->get(fieldOf(res, "/ColorSpace"));
        charge(budget, spaces.size());
        auto desc = array(file->get(fieldOf(spaces, name)));
        if (token(desc) != "/Separation")
            return 0;
        auto ink = token(desc);
        value(desc);
        U id = ref(value(desc));
        if (!id || !file->objects.contains(id))
            return 0;
        auto &o = file->objects.at(id);
        if (fieldOf(o.dict, "/FunctionType") != "0" || fieldOf(o.dict, "/BitsPerSample") != "8")
            return ink == "/Black" ? UINT32_MAX : 0;
        if (!tints.contains(id)) {
            auto n = integer(array(fieldOf(o.dict, "/Size")));
            if (!n || n > 4096)
                return 0;
            auto vals = File::data(o, budget);
            if (vals.size() != n * 3)
                return 0;
            tints.emplace(id, std::move(vals));
        }
        return id;
    }
    Str tint(U spot, double v) {
        if (!spot)
            return hexColor(v, v, v);
        if (spot == UINT32_MAX)
            return hexColor(1 - v, 1 - v, 1 - v);
        auto &b = tints.at(spot);
        auto n = b.size() / 3;
        size_t i = size_t(std::clamp(v, 0., 1.) * (n - 1) + .5) * 3;
        return hexColor(b[i] / 255., b[i + 1] / 255., b[i + 2] / 255.);
    }
    std::map<U,CharacterMap> cmaps;
    std::map<S,FontCodes> encodings;
    const CharacterMap *cmap(S object) {
        U id=ref(object);
        if (!id || !file->objects.contains(id)) return nullptr;
        auto [it,fresh]=cmaps.try_emplace(id);
        if (fresh) {
            try {
                auto data=File::data(file->objects.at(id),budget);
                it->second.read(view(data),budget);
            } catch (const std::runtime_error &) {
                it->second={};
            }
        }
        auto &map=it->second;
        return map.identity || !map.cid.empty() || !map.unicode.empty() ? &map : nullptr;
    }
    const FontCodes &encoding(S font) {
        auto [it,fresh]=encodings.try_emplace(font);
        auto &e=it->second;
        if (fresh) {
            S raw=fieldOf(font,"/Encoding"), enc=file->get(raw);
            e.identity=nameIs(enc,"/Identity-H");
            e.composite=e.identity || fieldOf(font,"/Subtype")=="/Type0";
            if (e.composite && !e.identity) e.encoding=cmap(raw);
            e.toUnicode=cmap(fieldOf(font,"/ToUnicode"));
            if (!e.composite) {
                e.mac=enc=="/MacRomanEncoding" || fieldOf(enc,"/BaseEncoding")=="/MacRomanEncoding";
                e.win=enc=="/WinAnsiEncoding" || fieldOf(enc,"/BaseEncoding")=="/WinAnsiEncoding";
                auto baseEncoding=enc.starts_with('/')?enc:fieldOf(enc,"/BaseEncoding");
                e.cyrillic=cyrillic_encoding(file->get(baseEncoding));
                if(enc.empty())e.cyrillic=cyrillic_encoding(fieldOf(font,"/BaseFont"),true);
                auto d=array(file->get(fieldOf(enc,"/Differences")));
                charge(budget,d.size());
                U index=0;
                while (!d.empty()) {
                    S name=token(d);
                    if (!name.starts_with('/')) { index=integer(name); continue; }
                    if (index>255) continue;
                    if(name.size()>128){++index;continue;}
                    Str decoded;
                    if(name.find('#')!=S::npos){
                        while(!name.empty()){
                            U hex=0;
                            if(name[0]=='#' && name.size()>=3 &&
                               ::cpv::read_number(name.data()+1,name.data()+3,hex,16).ptr==name.data()+3){
                                decoded+=char(hex);
                                name.remove_prefix(3);
                            }else{decoded+=name.front();name.remove_prefix(1);}
                        }
                        name=decoded;
                    }
                    name=name.substr(0,name.find('.'));
                    if (name.starts_with("/uni") && name.size()==8) name.remove_prefix(4);
                    else if (name.starts_with("/u") && name.size()>=6 && name.size()<=8) name.remove_prefix(2);
                    else {
                        // Common Cyrillic Differences in older Type 1 and
                        // TrueType subsets without a ToUnicode stream.
                        if(name.starts_with("/afii")){
                            U id=integer(name.substr(5));
                            if(id>=10017 && id<=10049)
                                e.differences[index]=id==10023?0x401:0x410+id-10017-(id>10023);
                            if(id>=10065 && id<=10097)
                                e.differences[index]=id==10071?0x451:0x430+id-10065-(id>10071);
                            if((id>=10051&&id<=10062)||(id>=10099&&id<=10110)){
                                static constexpr U extra[]={0x402,0x403,0x404,0x405,0x406,0x407,
                                                            0x408,0x409,0x40a,0x40b,0x40c,0x40e};
                                e.differences[index]=id<10099?extra[id-10051]:extra[id-10099]+80;
                            }
                            if(id==10145||id==10193)e.differences[index]=id==10145?0x40f:0x45f;
                            if(id==10050||id==10098)e.differences[index]=id==10050?0x490:0x491;
                            if(id==61352)e.differences[index]=0x2116;
                        }else if(name.size()==2 && ((name[1]>='A'&&name[1]<='Z')||(name[1]>='a'&&name[1]<='z')))
                            e.differences[index]=U(name[1]);
                        else if(auto u=namedGlyph(name.substr(1)))e.differences[index]=u;
                        ++index;continue;
                    }
                    U v{};
                    auto r=::cpv::read_number(name.data(),name.data()+name.size(),v,16);
                    if (r.ec==std::errc() && r.ptr==name.data()+name.size() && v<=0x10ffff && (v<0xd800 || v>0xdfff)) e.differences[index]=v;
                    ++index;
                }
            }
        }
        return e;
    }
    // A Type 3 bullet may map to a Unicode character that has no outline
    // in the fallback face. Accept self-contained vector procedures only.
    bool type3(S font, const std::vector<FontCodes::Unit>& units, State& st, U depth) {
        if (depth>=12 || units.empty()) return false;
        auto field=[&](S dict,S name){
            charge(budget,dict.size());
            return file->get(fieldOf(dict,name));
        };
        S procs=field(font,"/CharProcs");
        auto diff=array(field(field(font,"/Encoding"),"/Differences"));
        auto widths=values(array(field(font,"/Widths")),256);
        auto mat=array(field(font,"/FontMatrix"));
        if (procs.empty() || diff.empty() || widths.empty() || values(mat,7).size()!=6) return false;
        Matrix fm=matrix(mat);
        U first=integer(fieldOf(font,"/FirstChar"));
        std::array<S,256> names{};
        charge(budget,diff.size());
        U index=0;
        for (S item=token(diff); !item.empty(); item=token(diff)) {
            if (!item.starts_with('/')) index=integer(item);
            else if (index<256) names[index++]=item;
        }
        // Validate every distinct procedure before adding any marks. The
        // allowed operators cannot invoke another glyph or load resources.
        static constexpr S pathOps[]={"m","l","c","v","y","h","re","w","j","J","n",
            "f","f*","F","s","S","b","B","b*","B*","q","Q","cm"};
        std::map<U,Bytes> paths;
        for (auto u:units) {
            if (u.id>=256 || u.id<first || u.id-first>=widths.size() || names[u.id].empty())
                return false;
            auto [pos,fresh]=paths.try_emplace(u.id);
            if (fresh) {
                charge(budget,procs.size());
                U key=ref(fieldOf(procs,names[u.id]));
                if (!key || !file->objects.contains(key)) return false;
                pos->second=File::data(file->objects.at(key),budget);
                S q=view(pos->second);
                if (q.empty() || q.size()>65536) return false;
                bool header=false,coloured=false;
                for (S op=token(q);!op.empty();op=token(q)) {
                    if (digit(op[0]) || op[0]=='.' || op[0]=='-' || op[0]=='+') continue;
                    if (!header) {
                        if (op!="d0" && op!="d1") return false;
                        header=true;
                        coloured=op=="d0";
                    } else if (std::find(std::begin(pathOps),std::end(pathOps),op)==std::end(pathOps) &&
                               !(coloured && (op=="rg" || op=="RG" || op=="g" || op=="G" ||
                                              op=="k" || op=="K"))) return false;
                }
                if (!header) return false;
            }
            charge(budget,pos->second.size());
        }
        double dx=0,dy=0;
        for (auto u:units) {
            if (st.mode!=3 && st.mode!=7) {
                auto glyph=st;
                glyph.m=st.m*st.text*Matrix{st.font*st.textScale,0,0,st.font,dx,st.rise+dy}*fm;
                paint(view(paths.at(u.id)),{},glyph,depth+1);
            }
            const double width=widths[u.id-first]*st.font;
            dx+=(width*fm.a+st.charSpace+(u.space?st.wordSpace:0))*st.textScale;
            dy+=width*fm.b;
        }
        st.text=st.text*Matrix{1,0,0,1,dx,dy};
        return true;
    }
    std::map<U,U> sansOutlines;
    bool sansText(const std::vector<FontCodes::Unit>& units, State& st, const std::vector<double>& widths,
                  U first, bool bold, bool italic) {
        for(auto unit:units)if(!sansGlyph(unit.scalar).regular)return false;
        SvgPage::TextRun run;
        Str marks;
        double advance=0;
        const double scale=st.font/1000;
        const U mode=st.mode&3;
        for(auto unit:units){
            const auto face=sansGlyph(unit.scalar);
            const double nominal=bold?face.bold:face.regular;
            const double width=unit.id>=first && unit.id-first<widths.size() ? widths[unit.id-first] : nominal;
            if(!face.path.empty() && mode!=3 && std::abs(scale)>1e-8){
                auto [it,fresh]=sansOutlines.try_emplace(unit.scalar,U(page.assets.outlines.size()));
                if(fresh)page.outline(Str(face.path));
                auto m=st.m*st.text*Matrix{scale*st.textScale*nominal/face.regular,0,
                    italic?scale*st.textScale*.21:0,scale,advance,st.rise};
                page.includeGlyph(run,it->second,m);
                const auto thickness=(bold?133.:82.)+(mode==2?st.width/std::abs(scale):0.);
                marks+="<path data-outline=\""+std::to_string(it->second)+"\" fill=\"none\" stroke=\""+
                    (mode==1?st.stroke:st.fill)+"\" stroke-opacity=\""+fmt(mode==1?st.CA:st.ca)+
                    "\" stroke-linejoin=\"round\" stroke-width=\""+fmt(thickness)+"\""+m.svg()+"/>";
                if(marks.size()>512u*1024)return false;
            }
            advance+=(width*scale+st.charSpace+(unit.space?st.wordSpace:0))*st.textScale;
        }
        if(!marks.empty())page.addText(std::move(marks),run);
        st.text=st.text*Matrix{1,0,0,1,advance,0};
        return true;
    }
    bool glyphs(S text, S res, std::optional<S> &fontGroup, State &st, Str &readable, size_t &count, U depth) {
        if (!file || st.fontKey.empty() || text.size() > 4096)
            return false;
        auto lookup = [&](S d, S name) {
            charge(budget, d.size());
            return file->get(fieldOf(d, name));
        };
        // A document-wide resource dictionary can contain thousands of
        // images. Resolve its Font entry once per content stream, including
        // an empty entry. Each nested form has its own resource scope.
        if (!fontGroup) fontGroup=lookup(res,"/Font");
        S font = lookup(*fontGroup, st.fontKey);
        if (font.empty())
            return false;
        const auto &e=encoding(font);
        Str decoded;
        auto units=e.units(text,decoded);
        readable=std::move(decoded);
        count=units.size();
        charge(budget,readable.size());
        bool identity=e.composite;
        if (!page.detailed || (identity && !e.identity && !e.encoding)) return false;
        if (!identity && fieldOf(font,"/Subtype")=="/Type3") return type3(font,units,st,depth);
        const Widths *metrics = nullptr;
        B mapping;
        if (identity) {
            auto descendants = array(lookup(font, "/DescendantFonts"));
            font = file->get(value(descendants));
            auto map = fieldOf(font, "/CIDToGIDMap");
            if (font.empty()) return false;
            if (!map.empty() && map != "/Identity") {
                auto id = ref(map);
                if (!id || !file->objects.contains(id)) return false;
                auto [it, fresh] = gidMaps.try_emplace(id);
                if (fresh) it->second = File::data(file->objects.at(id),budget);
                mapping = it->second;
                if (mapping.empty() || mapping.size()%2) return false;
            }
            auto it=cidWidths.find(font);
            if (it==cidWidths.end())
                it=cidWidths.try_emplace(font, array(lookup(font, "/W")), lookup(font, "/DW"), budget).first;
            metrics = &it->second;
        }
        auto desc = lookup(font, "/FontDescriptor");
        auto id = ref(fieldOf(desc, "/FontFile2"));
        if (!identity && !id && fieldOf(font,"/Subtype")=="/Type1" &&
            fieldOf(desc,"/FontFile").empty() && fieldOf(desc,"/FontFile3").empty()) {
            auto name=fieldOf(font,"/BaseFont");
            if(name=="/Helvetica" || name=="/Helvetica-Bold" || name=="/Helvetica-Oblique" ||
               name=="/Helvetica-BoldOblique") {
                auto w=values(array(lookup(font,"/Widths")),256);
                return sansText(units, st, w, integer(fieldOf(font,"/FirstChar")),
                                name.find("Bold")!=S::npos,name.ends_with("Oblique"));
            }
        }
        auto draw = [&](const U key, auto &face, bool cidCff = false) {
            auto widths = values(array(lookup(font, "/Widths")), 256);
            U first = integer(fieldOf(font, "/FirstChar"));
            double advance = 0;
            Str marks;
            SvgPage::TextRun run;
            for (auto unit:units) {
                U code=unit.id, gid=0;
                if (!identity || cidCff) gid=face.map(code);
                else if (mapping.empty()) gid=code;
                else if (code<mapping.size()/2) gid=be(mapping,2*code,2);
                if constexpr (std::is_same_v<std::remove_reference_t<decltype(face)>,OutlineFont>) {
                    if (unit.scalar && ((!identity && code!=unit.scalar && !e.mac) || !gid || gid>=face.glyphs)) {
                        auto mapped=face.map(unit.scalar);
                        if (mapped && mapped<face.glyphs) gid=mapped;
                    }
                }
                // An Identity-H subset can start its real outlines at
                // glyph zero. An explicit zero CID with a Unicode entry
                // is distinct from a failed or missing mapping.
                const bool explicitZero=identity && e.identity && !cidCff && mapping.empty() &&
                    !code && unit.scalar && !e.encoding;
                if ((!gid && !explicitZero) || gid >= face.glyphs) return false;
                auto &shape = face.shape(gid);
                double scale = st.font / face.em;
                auto m = st.m * st.text * Matrix{scale * st.textScale, 0, 0, scale, advance, st.rise};
                if (!shape.empty()) {
                    auto [it, fresh] = outlines.try_emplace({key, gid}, U(page.assets.outlines.size()));
                    if (fresh) {
                        charge(budget, shape.size());
                        page.outline(shape);
                    }
                    page.includeGlyph(run,it->second,m);
                    const auto mode=st.mode&3;
                    marks += "<path data-outline=\"" + std::to_string(it->second) + "\" fill=\"" +
                             (mode==1?"none":st.fill) + "\" fill-opacity=\"" + fmt(st.ca) + "\"";
                    if((mode==1||mode==2) && std::abs(scale)>1e-8){
                        marks+=" stroke=\""+st.stroke+"\" stroke-opacity=\""+fmt(st.CA)+
                               "\" stroke-width=\""+fmt(st.width/std::abs(scale))+"\"";
                    }
                    marks+=m.svg()+"/>";
                }
                if (marks.size() > 512u * 1024)
                    return false;
                double width = metrics ? metrics->width(code) :
                    code >= first && code - first < widths.size() ? widths[code - first] / 1000 : face.advance(gid);
                advance +=
                    (width * st.font + st.charSpace + (unit.space ? st.wordSpace : 0)) * st.textScale;
            }
            if (!marks.empty() && st.mode!=3 && st.mode!=7)
                page.addText(std::move(marks),run);
            st.text = st.text * Matrix{1, 0, 0, 1, advance, 0};
            return true;
        };
        auto cff = ref(fieldOf(desc, "/FontFile3"));
        if (!id && cff && file->objects.contains(cff) &&
            fieldOf(file->objects.at(cff).dict,"/Subtype")=="/OpenType" &&
            fieldOf(font,"/Subtype")!="/CIDFontType0" && fieldOf(font,"/Subtype")!="/Type1")
            id=cff;
        if (id && file->objects.contains(id)) {
            auto [it, fresh] = fonts.try_emplace(id);
            if (fresh && fonts.size() <= 32)
                it->second = std::make_shared<OutlineFont>(File::data(file->objects.at(id), budget));
            return it->second && draw(id, *it->second);
        }
        if (!cff || !file->objects.contains(cff))
            return false;
        auto &o = file->objects.at(cff);
        bool ot=fieldOf(o.dict,"/Subtype")=="/OpenType";
        if (!ot && fieldOf(o.dict, "/Subtype") != (identity ? "/CIDFontType0C" : "/Type1C"))
            return false;
        auto [it, fresh] = compact.try_emplace(std::pair{cff, fieldOf(font, "/Encoding")});
        if (fresh && compact.size() <= 32) {
            auto diff = array(lookup(lookup(font, "/Encoding"), "/Differences"));
            auto encoding = lookup(font, "/Encoding");
            bool winAnsi = encoding=="/WinAnsiEncoding" || fieldOf(encoding,"/BaseEncoding")=="/WinAnsiEncoding";
            auto data=File::data(o,budget);
            if (ot) {
                U count=be(data,4,2);
                check(count<=256);
                for (U i=0;i<count;++i) {
                    U pos=12+16*i;
                    if (view(slice(data,pos,4))!="CFF ") continue;
                    auto sub=slice(data,be(data,pos+8),be(data,pos+12));
                    data=Bytes(sub.begin(),sub.end());
                    break;
                }
            }
            it->second=std::make_shared<CompactFont>(std::move(data),diff,winAnsi,identity);
        }
        return it->second && draw(cff, *it->second, identity);
    }
    static U sample(B b,size_t stride,U bits,U x,U y) {
        size_t i=size_t(y)*stride+x*bits/8;
        if (bits==16) return 256*b[i]+b[i+1];
        if (bits==8) return b[i];
        return (b[i]>>(8-bits-(x*bits%8)))&((1u<<bits)-1);
    }
    // ISO 32000 Flate row predictors for packed raster and mask
    // streams. Reconstruct in place, compacting away PNG filter bytes.
    bool samples(Bytes &data, S dict, U w, U h, U n,U bits=8) {
        auto params = file->get(fieldOf(dict,"/DecodeParms"));
        if (params.starts_with('[')) {
            auto list = array(params);
            for (S next=value(list);!next.empty();next=value(list)) params=file->get(next);
        }
        if (params.empty() || params == "null") return true;
        auto field = [&](S key, U fallback) {
            auto item = fieldOf(params,key);
            return item.empty() ? fallback : integer(item);
        };
        U predictor = field("/Predictor",1);
        if (predictor == 1) return true;
        if (field("/Columns",1)!=w || field("/Colors",1)!=n || field("/BitsPerComponent",8)!=bits ||
            (predictor != 2 && (predictor<10 || predictor>15))) return false;
        size_t stride=(size_t(w)*n*bits+7)/8;
        if (predictor==2 && bits!=8) {
            if (data.size()!=stride*h) return false;
            for (U y=0;y<h;++y) for (U x=n;x<w*n;++x) {
                U v=sample(data,stride,bits,x,y)+sample(data,stride,bits,x-n,y);
                auto p=data.data()+stride*y+x*bits/8;
                if (bits==16) { p[0]=uint8_t(v>>8);p[1]=uint8_t(v); }
                else {
                    U shift=8-bits-(x*bits%8), mask=((1u<<bits)-1)<<shift;
                    *p=uint8_t((*p&~mask)|((v<<shift)&mask));
                }
            }
            return true;
        }
        n=(bits*n+7)/8;
        if (data.size() != (stride+(predictor!=2))*h) return false;
        auto src = data.data();
        auto dst = src;
        for (U y=0; y<h; ++y) {
            U mode = predictor==2 ? 1 : *src++;
            if (mode>4) return false;
            for (size_t x=0; x<stride; ++x) {
                int a=x>=n ? *(dst-n) : 0, b=y ? *(dst-stride) : 0;
                int v=mode==1 ? a : mode==2 ? b : mode==3 ? (a+b)/2 : 0;
                if (mode==4) {
                    int c=x>=n && y ? *(dst-stride-n) : 0;
                    int da=std::abs(b-c),db=std::abs(a-c),dc=std::abs(a+b-2*c);
                    v=da<=db && da<=dc ? a : db<=dc ? b : c;
                }
                *dst++ = uint8_t(*src++ + v);
            }
        }
        data.resize(stride*h);
        return true;
    }
    void shading(S name, S resources, const State &st) {
        if(gradients>=128 || !st.ca)return;
        auto resolve=[&](S v){return file?file->get(v):v;};
        auto get=[&](S dict,S key){
            charge(budget,dict.size());
            return resolve(fieldOf(dict,key));
        };
        auto shade=file?get(get(resources,"/Shading"),name):name;
        const bool radial=get(shade,"/ShadingType")=="3";
        if(!radial && get(shade,"/ShadingType")!="2")return;
        auto extend=array(get(shade,"/Extend"));
        bool before=token(extend)=="true",after=token(extend)=="true";
        auto xy=values(array(get(shade,"/Coords")));
        auto cs=get(shade,"/ColorSpace");
        U channels=cs=="/DeviceGray"?1:cs=="/DeviceRGB"?3:cs=="/DeviceCMYK"?4:0;
        if(!channels){
            auto space=array(cs);
            if(token(space)!="/ICCBased")return;
            channels=integer(get(resolve(value(space)),"/N"));
            if(channels!=1 && channels!=3 && channels!=4)return;
        }
        bool reverse=false;
        auto id="shade"+std::to_string(++gradients);
        Str tag=radial?"radialGradient":"linearGradient";
        Str xml="<defs><"+tag+" id=\""+id+"\" gradientUnits=\"userSpaceOnUse\"";
        if(radial){
            if(xy.size()!=6 || xy[2]<0 || xy[5]<0)return;
            reverse=xy[2]>xy[5];
            if(reverse){
                for(U i=0;i<3;++i)std::swap(xy[i],xy[i+3]);
                std::swap(before,after);
            }
            if(std::hypot(xy[0]-xy[3],xy[1]-xy[4])>=xy[5]-xy[2])return;
            xml+=" fx=\""+fmt(xy[0])+"\" fy=\""+fmt(xy[1])+"\" fr=\""+fmt(xy[2])+
                 "\" cx=\""+fmt(xy[3])+"\" cy=\""+fmt(xy[4])+"\" r=\""+fmt(xy[5])+"\">";
        }else{
            if(xy.size()!=4 || (xy[0]==xy[2] && xy[1]==xy[3]))return;
            xml+=" x1=\""+fmt(xy[0])+"\" y1=\""+fmt(xy[1])+"\" x2=\""+fmt(xy[2])+"\" y2=\""+fmt(xy[3])+"\">";
        }
        auto fn=get(shade,"/Function");
        const std::vector<double> unit{0,1};
        if(values(array(get(fn,"/Domain")))!=unit)return;
        auto domain=values(array(get(shade,"/Domain")));
        if(!domain.empty() && domain!=unit)return;
        std::vector<S> functions;
        std::vector<double> bounds{0},encode;
        if(get(fn,"/FunctionType")=="3"){
            auto group=array(get(fn,"/Functions"));
            while(!group.empty()){
                auto part=value(group);
                if(part.empty())break;
                if(functions.size()>=32)return;
                functions.push_back(resolve(part));
            }
            for(double t:values(array(get(fn,"/Bounds")),32)){
                if(t<=bounds.back() || t>=1)return;
                bounds.push_back(t);
            }
            encode=values(array(get(fn,"/Encode")),64);
            if(bounds.size()!=functions.size() || encode.size()!=2*functions.size())return;
        }else{
            functions.push_back(fn);
            encode=unit;
        }
        bounds.push_back(1);
        // Keep both colours at a discontinuity. Reverse the complete stop list
        // for a shrinking radial shading, including coincident stops.
        std::vector<Str> stops;
        for(size_t j=0;j<functions.size();++j){
            S part=functions[j];
            if(get(part,"/FunctionType")!="2" || values(array(get(part,"/Domain")))!=unit)return;
            auto a=values(array(get(part,"/C0"))), b=values(array(get(part,"/C1")));
            if(channels==1 && a.empty())a={0};
            if(channels==1 && b.empty())b={1};
            double exponent=num(get(part,"/N")),lo=encode[j*2],hi=encode[j*2+1];
            if(a.size()!=channels || b.size()!=channels || exponent<=0 || exponent>256 ||
               lo<0 || lo>1 || hi<0 || hi>1)return;
            U steps=exponent==1 && channels!=4 ? 1 : std::min(64u,255u/U(functions.size())-1);
            for(U k=0;k<=steps;++k){
                double u=double(k)/steps,t=std::lerp(bounds[j],bounds[j+1],u);
                double v=std::pow(std::lerp(lo,hi,u),exponent);
                double c[4]{};
                for(U i=0;i<channels;++i)c[i]=std::clamp(std::lerp(a[i],b[i],v),0.,1.);
                Str color=channels==4?cmyk(c[0],c[1],c[2],c[3]):
                          channels==3?hexColor(c[0],c[1],c[2]):hexColor(c[0],c[0],c[0]);
                stops.push_back("<stop offset=\""+fmt(reverse?1-t:t)+"\" stop-color=\""+color+"\"/>");
            }
        }
        if(reverse)std::reverse(stops.begin(),stops.end());
        for(auto &stop:stops)xml+=stop;
        xml+="</"+tag+"></defs>";
        // Clip groups are already active. Cover the page in shading coordinates
        // even when the CTM has changed since the clip was established.
        const auto &m=st.m;
        auto det=m.a*m.d-m.b*m.c;
        if(std::abs(det)<1e-10)return;
        using Corner=std::pair<double,double>;
        std::vector<Corner> corners;
        for(U j=0;j<4;++j){
            double x=((j==1 || j==2)?page.w:0)-m.e,y=(j>=2?page.h:0)-m.f;
            double u=(x*m.d-y*m.c)/det,v=(y*m.a-x*m.b)/det;
            if(!(std::abs(u)<1e7 && std::abs(v)<1e7))return;
            corners.emplace_back(u,v);
        }
        // /Extend defaults to [false false]. Clip in shading coordinates,
        // so skewed and rotated axes use the same limits as the colour ramp.
        if(!radial){
            auto cut=[&](U start,U end){
                auto side=[&](Corner p){
                    return (p.first-xy[start])*(xy[end]-xy[start])+
                           (p.second-xy[start+1])*(xy[end+1]-xy[start+1]);
                };
                if(corners.empty())return;
                auto last=corners.back();
                std::vector<Corner> clipped;
                for(auto p:corners){
                    double a=side(last),b=side(p);
                    if((a<0)!=(b<0)){
                        auto t=a/(a-b);
                        clipped.emplace_back(std::lerp(last.first,p.first,t),std::lerp(last.second,p.second,t));
                    }
                    if(b>=0)clipped.push_back(p);
                    last=p;
                }
                corners=std::move(clipped);
            };
            if(!before)cut(0,2);
            if(!after)cut(2,0);
            if(corners.size()<3)return;
        }
        Str shape;
        for(auto [u,v]:corners)shape+=(shape.empty()?"M":"L")+fmt(u)+" "+fmt(v);
        if(radial){
            auto circle=[&](U j){
                auto x=xy[j],y=xy[j+1],r=xy[j+2];
                Str arc="A"+fmt(r)+" "+fmt(r)+" 0 1 0 ";
                return "M"+fmt(x-r)+" "+fmt(y)+arc+fmt(x+r)+" "+fmt(y)+arc+fmt(x-r)+" "+fmt(y);
            };
            if(!after)shape=circle(3);
            if(!before&&xy[2]>0){
                // Clip the inner disc out of the page or outer disc.
                shape+="Z"+circle(0);
            }
        }
        page.add(std::move(xml));
        page.add("<path d=\""+shape+"Z\" fill-rule=\"evenodd\" fill=\"url(#"+id+")\" opacity=\""+fmt(st.ca)+"\""+m.svg()+"/>");
    }
    B jbig2Stream(const Object& obj,B input,Bytes& combined){
        charge(budget, input.size());
        auto params = file->get(fieldOf(obj.dict, "/DecodeParms"));
        if (params.starts_with('[')) {
            auto list = array(params);
            for (S next=value(list);!next.empty();next=value(list)) params=file->get(next);
        }
        if (auto globals = ref(fieldOf(params,"/JBIG2Globals"))) {
            check(file->objects.contains(globals));
            combined = File::data(file->objects.at(globals),budget);
            check(combined.size()+input.size() <= (32u<<20));
            combined.insert(combined.end(),input.begin(),input.end());
            input = combined;
        }
        return input;
    }
    void object(S name, S res, State st, U depth) {
        charge(budget, res.size());
        auto group = file->get(fieldOf(res, "/XObject"));
        charge(budget, group.size());
        auto key = ref(fieldOf(group, name));
        auto entry = file->objects.find(key);
        if (entry == file->objects.end())
            return;
        drawObject(entry->second,key,res,st,depth);
    }
    // Inline images use the same colour, filter and stencil pipeline as
    // named images, but their pixels have no reusable object number.
    void inlineImage(S& input,S res,State st,U depth){
        Str dict="<< /Subtype /Image";
        for(unsigned count=0;;++count){
            auto key=token(input);
            if(key=="ID")break;
            check(count<48&&key.starts_with('/'));
            auto val=token(input);
            check(!val.empty()&&dict.size()+key.size()+val.size()<16384);
            static constexpr std::pair<S,S> names[]={
                {"/W","/Width"},{"/H","/Height"},{"/BPC","/BitsPerComponent"},
                {"/CS","/ColorSpace"},{"/D","/Decode"},{"/DP","/DecodeParms"},
                {"/F","/Filter"},{"/IM","/ImageMask"},{"/I","/Interpolate"}};
            for(auto [from,to]:names)if(key==from)key=to;
            if(key=="/ColorSpace"){
                if(val=="/G")val="/DeviceGray";
                if(val=="/RGB")val="/DeviceRGB";
                if(val=="/CMYK")val="/DeviceCMYK";
            }
            dict+=' ';dict+=key;dict+=' ';dict+=val;
        }
        dict+=" >>";
        check(!input.empty()&&space(input.front()));
        input.remove_prefix(input.starts_with("\r\n")?2:1);
        const U w=integer(fieldOf(dict,"/Width")),h=integer(fieldOf(dict,"/Height"));
        dimensions(w,h);
        const bool stencil=fieldOf(dict,"/ImageMask")=="true";
        S cs=fieldOf(dict,"/ColorSpace"),filter=fieldOf(dict,"/Filter");
        U bits=stencil?1:integer(fieldOf(dict,"/BitsPerComponent"));
        U channels=stencil||cs=="/DeviceGray"?1:cs=="/DeviceRGB"?3:cs=="/DeviceCMYK"?4:0;
        size_t length=0;
        if(filter.empty()&&channels){
            // A raw scanline may contain the byte sequence " EI ". The
            // row pitch, including sub-byte padding, determines its end.
            check(bits==1||bits==2||bits==4||bits==8||bits==16);
            length=((size_t(w)*bits*channels+7)/8)*h;
            check(length<input.size()&&space(input[length]));
        }else{
            auto end=input.find("EI",1);
            while(end!=S::npos){
                if(space(input[end-1])&&(end+2==input.size()||delimiter(input[end+2]))){
                    S tail=input.substr(end+2);
                    trim(tail);
                    if(tail.empty()||(uint8_t(tail.front())>=32&&uint8_t(tail.front())<=126))break;
                }
                end=input.find("EI",end+2);
            }
            check(end!=S::npos);
            length=end-1;
            if(length&&input[length]=='\n'&&input[length-1]=='\r')--length;
        }
        auto data=bytes(input.substr(0,length));
        input.remove_prefix(length);
        check(token(input)=="EI");
        drawObject(Object{dict,data},0,res,st,depth);
    }
    void drawObject(Object obj,U key,S res,State st,U depth){
        charge(budget, obj.dict.size());
        S type = fieldOf(obj.dict, "/Subtype");
        if (type == "/Form") {
            if (obj.stream.empty()) return;
            auto m = fieldOf(obj.dict, "/Matrix");
            if (!m.empty())
                st.m = st.m * matrix(array(m));
            auto child = file->get(fieldOf(obj.dict, "/Resources"));
            auto decoded = File::data(obj, budget);
            U close=0;
            if(page.detailed){
                auto box=values(array(file->get(fieldOf(obj.dict,"/BBox"))));
                if(box.size()==4 && box[0]<box[2] && box[1]<box[3]){
                    Str path="M"+fmt(box[0])+" "+fmt(box[1])+"H"+fmt(box[2])+"V"+fmt(box[3])+"H"+fmt(box[0])+"Z";
                    page.add(page.clip(path,st.m,false));
                    ++close;
                }
                auto attributes=file->get(fieldOf(obj.dict,"/Group"));
                if(fieldOf(attributes,"/S")=="/Transparency" && fieldOf(attributes,"/I")=="true" && st.ca!=1){
                    // Composite the isolated group once. Applying the
                    // parent's alpha to each mark darkens overlaps.
                    page.add("<g opacity=\""+fmt(st.ca)+"\">");
                    st.ca=st.CA=1;
                    ++close;
                }
            }
            paint(view(decoded), child.empty() ? res : child, st, depth + 1);
            for(U j=0;j<close;++j)page.add("</g>");
        } else if (type == "/Image") {
            // Stencils still take the nonstroking colour at each Do.
            const auto identity=std::pair{key,res};
            if(auto found=images.find(identity);found!=images.end()){
                page.placeImage(found->second,st.m*Matrix{1,0,0,-1,0,1},st.ca);
                return;
            }
            auto w = integer(file->get(fieldOf(obj.dict, "/Width"))), h = integer(file->get(fieldOf(obj.dict, "/Height")));
            // A signature appearance may include an empty placeholder
            // alongside its real image. It has no samples to paint.
            if(!w && !h && obj.stream.empty() && fieldOf(obj.dict,"/Width")=="0" &&
               fieldOf(obj.dict,"/Height")=="0")return;
            dimensions(w, h);
            auto filter = fieldOf(obj.dict, "/Filter");
            Image im;
            Bytes buffer;
            if (filter.starts_with('[')) {
                S list = array(filter), first = token(list);
                if (token(list).empty()) filter = first;
            }
            auto payload=[&]() -> B {
                if (!filter.starts_with('[')) return obj.plain(buffer);
                buffer=File::data(obj,budget,true);
                return buffer;
            };
            if (filter.find("/DCT") != S::npos) {
                auto jpeg=payload();
                auto size = rasterSize(jpeg);
                check(size.first == w && size.second == h);
                charge(budget, size_t(w) * h);
                im = raster(jpeg, page.edge);
            } else if (filter.find("/JBIG2Decode")!=S::npos) {
                charge(budget,size_t(w)*h);
                Bytes combined;
                auto input=jbig2Stream(obj,payload(),combined);
                im = decode_pdf_jbig2(input,w,h,page.edge);
                auto range = values(array(fieldOf(obj.dict,"/Decode")));
                if (range.size()==2 && range[0]>range[1])
                    for (size_t i=0;i<im.pixels.size();i+=4)
                        for (U c=0;c<3;++c) im.pixels[i+c] ^= 255;
                if (fieldOf(obj.dict,"/ImageMask")=="true") {
                    for (size_t i=0;i<im.pixels.size();i+=4) im.pixels[i+3]=255-im.pixels[i];
                    auto id=page.storeImage(std::move(im));
                    page.placeImage(id,st.m * Matrix{1,0,0,-1,0,1},st.ca,st.fill);
                    return;
                }
            } else if (filter.find("/JPXDecode")!=S::npos) {
                auto encoded=payload();
                auto info=j2k_info(encoded);
                check(info.width==w && info.height==h);
                charge(budget,size_t(w)*h);
                im=decode_j2k(encoded,page.edge);
                if (!info.alphaConverted && fieldOf(obj.dict,"/SMaskInData")=="2") {
                    auto matte=values(array(fieldOf(obj.dict,"/Matte")));
                    if (matte.size()!=3) matte.assign(3,0);
                    for (size_t i=0;i<im.pixels.size();i+=4) {
                        U a=im.pixels[i+3];
                        if (a && a!=255) for (U c=0;c<3;++c) {
                            double base=matte[2-c]*255;
                            im.pixels[i+c]=uint8_t(std::clamp(base+(im.pixels[i+c]-base)*255/a,0.,255.)+.5);
                        }
                    }
                }
            } else {
                auto cs = file->get(fieldOf(obj.dict, "/ColorSpace"));
                if (cs.starts_with('/') && !cs.starts_with("/Device")) {
                    auto named=file->get(fieldOf(file->get(fieldOf(res,"/ColorSpace")),cs));
                    if (!named.empty()) cs=named;
                }
                auto bits=integer(file->get(fieldOf(obj.dict,"/BitsPerComponent")));
                bool stencil = fieldOf(obj.dict, "/ImageMask") == "true";
                if (stencil)
                    bits = 1;
                if (!bits || bits>16 || (bits&(bits-1)))
                    return;
                bool fax=filter.find("/CCITTFaxDecode")!=S::npos || filter.find("/CCF")!=S::npos;
                if (bits == 1 && (stencil || fax)) {
                    if (!stencil && cs != "/DeviceGray")
                        return;
                    auto placement = st.m * Matrix{1, 0, 0, -1, 0, 1};
                    if (stencil && stencils.contains(key)) {
                        page.placeImage(stencils.at(key), placement, st.ca, st.fill);
                        return;
                    }
                    auto params = file->get(fieldOf(obj.dict, "/DecodeParms"));
                    if (params.starts_with('[')) {
                        S list=array(params);
                        for (S next=value(list);!next.empty();next=value(list)) params=file->get(next);
                    }
                    auto k=num(fieldOf(params,"/K"));
                    bool reverse = fieldOf(params, "/BlackIs1") == "true";
                    auto decode = values(array(fieldOf(obj.dict, "/Decode")));
                    if (decode.size() == 2 && decode[0] > decode[1])
                        reverse = !reverse;
                    Bytes pix;
                    if(fax){
                        auto input=payload();
                        charge(budget,input.size());
                        pix=k<0?decode_tiff_fax(input,w,h,4,0,1,true):
                            decode_pdf_t4(input,w,h,k>0,fieldOf(params,"/EndOfLine")=="true",
                                          fieldOf(params,"/EncodedByteAlign")=="true");
                    }else{
                        pix=File::data(obj,budget);
                        if(!samples(pix,obj.dict,w,h,1,bits))return;
                    }
                    size_t stride = (w + 7) / 8;
                    check(pix.size() >= stride * h);
                    charge(budget, size_t(w) * h);
                    im = {w, h, Bytes(size_t(w) * h * 4, 255)};
                    for (U y = 0; y < h; ++y)
                        for (U x = 0; x < w; ++x) {
                            bool bit = (pix[y * stride + x / 8] >> (7 - x % 8)) & 1;
                            if (fax)
                                bit = !bit;
                            if (reverse)
                                bit = !bit;
                            auto dst = im.pixels.data() + 4ull * (y * w + x);
                            if (stencil && bit)
                                dst[3] = 0;
                            else if (!bit)
                                dst[0] = dst[1] = dst[2] = 0;
                        }
                    auto id = page.storeImage(std::move(im));
                    if (stencil&&key) stencils.emplace(key,id);
                    page.placeImage(id, placement, st.ca, stencil ? S(st.fill) : S{});
                    return;
                }
                if (!fieldOf(obj.dict,"/DecodeParms").empty() && filter.find("/Fl")==S::npos &&
                    filter.find("/LZW")==S::npos)
                    return;
                RasterColour colour(*file);
                cs=colour.components(cs,budget);
                auto indexed = array(cs);
                auto kind = token(indexed);
                if (kind == "/Separation") {
                    if (bits!=8) return;
                    // A single tint code indexes an interpolated sampled
                    // function. Build the RGB lookup once per image.
                    token(indexed);
                    auto base = file->get(value(indexed));
                    auto fn = ref(value(indexed));
                    if (base != "/DeviceCMYK" || !file->objects.contains(fn))
                        return;
                    const auto &function = file->objects.at(fn);
                    auto d = function.dict;
                    auto length = integer(array(fieldOf(d, "/Size")));
                    if (fieldOf(d, "/FunctionType") != "0" || fieldOf(d, "/BitsPerSample") != "8" ||
                        length < 2 || length > 4096 || num(fieldOf(d, "/Order"), 1) != 1)
                        return;
                    const std::vector<double> unit{0,1,0,1,0,1,0,1};
                    auto decode = values(array(fieldOf(d, "/Decode")));
                    auto encode = values(array(fieldOf(d, "/Encode")));
                    auto map = values(array(fieldOf(obj.dict, "/Decode")));
                    if (values(array(fieldOf(d, "/Domain"))) != std::vector<double>{0,1} ||
                        values(array(fieldOf(d, "/Range"))) != unit || (!decode.empty() && decode != unit) ||
                        (!encode.empty() && encode != std::vector<double>{0,double(length-1)}) ||
                        (!map.empty() && map != std::vector<double>{0,1} && map != std::vector<double>{1,0}))
                        return;
                    auto samples = File::data(function, budget);
                    check(samples.size() == 4 * length);
                    std::array<std::array<uint8_t,4>,256> colors;
                    for (U i = 0; i < 256; ++i) {
                        U x = (map.empty() || !map[0] ? i : 255-i) * (length-1);
                        U a = x/255, b = std::min(a+1,length-1), f = x%255;
                        auto ink = [&](U c) {
                            return (samples[4*a+c]*(255-f) + samples[4*b+c]*f + 127)/255;
                        };
                        for (U j=0; j<3; ++j)
                            colors[i][j] = uint8_t(((255-ink(2-j))*(255-ink(3))+127)/255);
                        colors[i][3] = 255;
                    }
                    auto pix = File::data(obj, budget);
                    check(pix.size() == size_t(w)*h);
                    im = {w, h, Bytes(4*pix.size())};
                    for (size_t i=0; i<pix.size(); ++i)
                        std::memcpy(im.pixels.data()+4*i, colors[pix[i]].data(), 4);
                } else if (kind == "/Indexed") {
                    auto base = colour.components(file->get(value(indexed)),budget);
                    auto last = integer(token(indexed));
                    check(last <= 255);
                    auto pal = value(indexed);
                    Bytes palette;
                    if (auto id = ref(pal); id && file->objects.contains(id))
                        palette = File::data(file->objects.at(id), budget);
                    else {
                        auto t = textString(pal);
                        palette.assign(t.begin(), t.end());
                        // A palette in a packed object has already been
                        // read along with its enclosing object stream.
                        if(obj.reader && obj.reader->aes && !pal.empty() &&
                           !std::less<>{}(pal.data(),obj.dict.data()) &&
                           std::less<>{}(pal.data(),obj.dict.data()+obj.dict.size()))
                            obj.reader->aes->stream(palette);
                    }
                    U channels = base == "/DeviceRGB" ? 3 : base == "/DeviceGray" ? 1 : base == "/DeviceCMYK" ? 4 : 0;
                    if (!channels || bits>8)
                        return;
                    check(palette.size() >= (last + 1) * channels);
                    auto pix=File::data(obj,budget);
                    if (!samples(pix,obj.dict,w,h,1,bits)) return;
                    if (bits<8) {
                        size_t stride=(size_t(w)*bits+7)/8;
                        check(pix.size()==stride*h);
                        charge(budget,size_t(w)*h);
                        Bytes expanded(size_t(w)*h);
                        for (U y=0;y<h;++y) for (U x=0;x<w;++x)
                            expanded[size_t(y)*w+x]=uint8_t(sample(pix,stride,bits,x,y));
                        pix=std::move(expanded);
                    }
                    check(pix.size() == size_t(w) * h);
                    Image table{last+1,1,Bytes((last+1)*4,255)};
                    for(U i=0;i<=last;++i) {
                        const auto *entry=palette.data()+i*channels;
                        auto dst=table.pixels.data()+i*4;
                        if(colour.ink)colour.ink.store(dst,entry[0]/255.,entry[1]/255.,entry[2]/255.,entry[3]/255.);
                        else for(U j=0;j<3;++j){
                            const auto v=entry[channels==1?0:2-j];
                            dst[j]=uint8_t(channels==4?((255-v)*(255-entry[3])+127)/255:v);
                        }
                    }
                    colour.apply(table);
                    im={w,h,Bytes(size_t(w)*h*4)};
                    for(size_t i=0;i<pix.size();++i)
                        std::memcpy(im.pixels.data()+4*i,table.pixels.data()+4*std::min(U(pix[i]),last),4);
                } else {
                    U n = cs == "/DeviceRGB" ? 3 : cs == "/DeviceGray" ? 1 : cs == "/DeviceCMYK" ? 4 : 0;
                    if (!n)
                        return;
                    // Unfiltered scans can be tens of megabytes. Use a view
                    // and validate the optional EOL counted in /Length.
                    B pix;
                    if (filter.empty()) {
                        charge(budget,obj.stream.size());
                        pix = obj.plain(buffer);
                    } else {
                        buffer = File::data(obj,budget);
                        if (!samples(buffer,obj.dict,w,h,n,bits)) return;
                        pix = buffer;
                    }
                    // Some producers encode the end-of-line inside Flate.
                    // Preserve every sample (even a final CR or LF), allowing
                    // only one line terminator after the complete raster.
                    size_t stride=(size_t(w)*n*bits+7)/8,length=stride*h;
                    check(pix.size() >= length);
                    auto end = view(pix.subspan(length));
                    check(end.empty() || end=="\n" || end=="\r" || end=="\r\n");
                    im = {w, h, Bytes(size_t(w) * h * 4, 255)};
                    auto decode=values(array(file->get(fieldOf(obj.dict,"/Decode"))));
                    auto keyRanges=values(array(file->get(fieldOf(obj.dict,"/Mask"))));
                    if (bits==8 && decode.empty() && keyRanges.empty()) {
                        if(colour.ink){
                            for(size_t i=0;i<size_t(w)*h;++i){
                                auto p=pix.data()+i*4;
                                colour.ink.store(im.pixels.data()+4*i,p[0]/255.,p[1]/255.,p[2]/255.,p[3]/255.);
                            }
                        }else for (size_t i=0;i<size_t(w)*h;++i)
                            for (U j=0;j<3;++j) {
                                U v=pix[n*i+(n==1?0:2-j)];
                                im.pixels[4*i+j]=uint8_t(n==4?((255-v)*(255-pix[4*i+3])+127)/255:v);
                            }
                    } else {
                        U maxCode=(1u<<bits)-1;
                        for (U y=0;y<h;++y) for (U x=0;x<w;++x) {
                            auto dst=im.pixels.data()+4ull*(size_t(y)*w+x);
                            bool clear=keyRanges.size()==2*n;
                            U c[4]{};
                            for (U k=0;k<n;++k) {
                                U v=sample(pix,stride,bits,x*n+k,y);
                                clear=clear && v>=keyRanges[2*k] && v<=keyRanges[2*k+1];
                                if (decode.size()==2*n) {
                                    double a=decode[2*k],b=decode[2*k+1];
                                    c[k]=U(255*std::clamp(a+(b-a)*v/maxCode,0.,1.)+.5);
                                } else c[k]=(v*255+maxCode/2)/maxCode;
                            }
                            if (clear) dst[3]=0;
                            if(colour.ink){
                                colour.ink.store(dst,c[0]/255.,c[1]/255.,c[2]/255.,c[3]/255.);
                                continue;
                            }
                            for (U j=0;j<3;++j) {
                                U v=c[n==1?0:2-j];
                                dst[j]=uint8_t(n==4?((255-v)*(255-c[3])+127)/255:v);
                            }
                        }
                    }
                    colour.apply(im);
                }
            }
            U soft=ref(fieldOf(obj.dict,"/SMask"));
            if (auto mask=soft?soft:ref(fieldOf(obj.dict,"/Mask")); mask && file->objects.contains(mask)) {
                auto &o=file->objects.at(mask);
                U mw=integer(fieldOf(o.dict,"/Width")),mh=integer(fieldOf(o.dict,"/Height"));
                U bits=soft?integer(fieldOf(o.dict,"/BitsPerComponent")):1;
                if (mw && mh && mw<=65535 && mh<=65535 && uint64_t(mw)*mh<=(32u<<20) &&
                    bits && bits<=16 && !(bits&(bits-1)) &&
                    (soft?fieldOf(o.dict,"/ColorSpace")=="/DeviceGray":fieldOf(o.dict,"/ImageMask")=="true")) {
                    try {
                        Bytes alpha;
                        auto maskFilter=fieldOf(o.dict,"/Filter");
                        const bool jbigMask=!soft && maskFilter.find("/JBIG2Decode")!=S::npos;
                        if(jbigMask){
                            charge(budget,size_t(mw)*mh);
                            Bytes temp,combined;
                            B data;
                            if(maskFilter=="/JBIG2Decode")data=o.plain(temp);
                            else {
                                temp=File::data(o,budget,true);
                                data=temp;
                            }
                            auto input=jbig2Stream(o,data,combined);
                            U factor=1;
                            if(mw==w&&mh==h){
                                for(U k:{2u,4u,8u})if((mw+k-1)/k==im.width && (mh+k-1)/k==im.height){
                                    factor=k;
                                    break;
                                }
                            }
                            alpha=pdf_jbig2_mask(input,mw,mh,factor);
                            mw=(mw+factor-1)/factor;
                            mh=(mh+factor-1)/factor;
                            bits=8;
                        }else if(soft && bits==8 && (maskFilter=="/DCTDecode"||maskFilter=="/DCT")){
                            Bytes temp;
                            auto jpeg=o.plain(temp);
                            auto size=rasterSize(jpeg);
                            check(size.first==mw && size.second==mh);
                            charge(budget,jpeg.size());
                            charge(budget,size_t(mw)*mh);
                            auto plane=raster(jpeg,0);
                            alpha.resize(size_t(mw)*mh);
                            for(size_t j=0;j<alpha.size();++j)alpha[j]=plane.pixels[4*j];
                        }else alpha=File::data(o,budget);
                        auto decode=values(array(fieldOf(o.dict,"/Decode")));
                        auto matte=values(array(fieldOf(o.dict,"/Matte")));
                        // JBIG2 already supplied black coverage. Packed PDF
                        // stencils instead paint sample 0 by default.
                        bool reverse=(decode.size()==2 && decode[0]>decode[1])!=(!soft&&!jbigMask);
                        size_t stride=(size_t(mw)*bits+7)/8;
                        check((jbigMask||samples(alpha,o.dict,mw,mh,1,bits)) && alpha.size()==stride*mh);
                        U limit=(1u<<bits)-1;
                        auto at=[&](U x,U y) {return (sample(alpha,stride,bits,x,y)*255+limit/2)/limit;};
                        bool smooth=fieldOf(o.dict,"/Interpolate")=="true" && (mw!=im.width || mh!=im.height);
                        for (U y=0;y<im.height;++y) {
                            auto dst=im.pixels.data()+size_t(y)*im.width*4;
                            U row=U((2ull*y+1)*mh/(2*im.height));
                            for (U x=0;x<im.width;++x,dst+=4) {
                                U a;
                                if (smooth) {
                                    double u=std::clamp((x+.5)*mw/im.width-.5,0.,double(mw-1));
                                    double v=std::clamp((y+.5)*mh/im.height-.5,0.,double(mh-1));
                                    U i=U(u),j=U(v),ix=std::min(i+1,mw-1),jy=std::min(j+1,mh-1);
                                    a=U(std::lerp(std::lerp(double(at(i,j)),double(at(ix,j)),u-i),
                                                  std::lerp(double(at(i,jy)),double(at(ix,jy)),u-i),v-j)+.5);
                                } else a=at(mw==im.width?x:U((2ull*x+1)*mw/(2*im.width)),row);
                                if(soft && decode.size()==2)
                                    a=U(255*std::clamp(std::lerp(decode[0],decode[1],a/255.),0.,1.)+.5);
                                else if(reverse)a=255-a;
                                dst[3]=uint8_t(a);
                                if (a && a<255 && (matte.size()==3 || matte.size()==1)) for (U k=0;k<3;++k) {
                                    double v=matte[matte.size()==1?0:2-k]*255;
                                    dst[k]=uint8_t(std::clamp(v+(dst[k]-v)*255/a,0.,255.)+.5);
                                }
                            }
                        }
                    } catch (const std::runtime_error &) {}
                }
            }
            auto id=page.storeImage(std::move(im));
            if(key)images.emplace(identity,id);
            page.placeImage(id,st.m * Matrix{1, 0, 0, -1, 0, 1}, st.ca);
        }
    }
    void paint(S input, S resources, State st, U depth = 0);
};
void Paint::paint(S input, S resources, State st, U depth) {
    check(depth <= 12);
    std::vector<State> stack;
    std::vector<S> args;
    std::map<S, S> aliases;
    // Only recognize definitions of a single drawing operator in the DSC prolog.
    // Never submit the prolog itself to the page renderer.
    if (!file && !resources.empty()) {
        S prolog = resources.substr(0, 2u << 20);
        for (U i = 0; i < 8192; ++i) {
            auto off = prolog.find('/');
            if (off == S::npos)
                break;
            prolog.remove_prefix(off + 1);
            size_t len = 0;
            while (len < prolog.size() && len < 40 && !delimiter(prolog[len]))
                ++len;
            auto key = prolog.substr(0, len);
            prolog.remove_prefix(len);
            trim(prolog);
            if (!len || !prolog.starts_with('{'))
                continue;
            prolog.remove_prefix(1);
            trim(prolog);
            len = 0;
            while (len < prolog.size() && len < 40 && !delimiter(prolog[len]))
                ++len;
            S op = prolog.substr(0, len);
            prolog.remove_prefix(len);
            trim(prolog);
            if (len && prolog.starts_with('}'))
                aliases[key] = op;
        }
    }
    U initialClips = st.clipDepth;
    auto closeClips = [&](U count) {
        while (st.clipDepth > count) {
            page.add("</g>");
            --st.clipDepth;
        }
    };
    Str path;
    SvgPage::TextRun bounds;
    double x = 0, y = 0;
    auto v = [&](size_t i) { return i <= args.size() ? num(args[args.size() - i]) : 0.; };
    auto point = [&](S code, double u, double t) {
        x = u;
        y = t;
        if(path.empty())bounds={};
        bounds.left=std::min(x,bounds.left);bounds.right=std::max(x,bounds.right);
        bounds.top=std::min(y,bounds.top);bounds.bottom=std::max(y,bounds.bottom);
        path += Str(code) + fmt(x) + " " + fmt(y) + " ";
    };
    std::optional<S> fontGroup;
    auto drawText = [&](S s) {
        auto text = textString(s);
        if (text.empty())
            return;
        Str readable;
        size_t count=text.size();
        try {
            if (glyphs(text, resources, fontGroup, st, readable, count, depth)) return;
        } catch (const std::runtime_error &) {
            // Keep a complete Unicode fallback if outline rendering failed.
        }
        if (readable.empty()) {
            auto encoding=file?Cyrillic::none:cyrillic_encoding(st.fontKey,true);
            for(unsigned char c:text)CharacterMap::append(readable,cyrillic_byte(encoding,c));
        }
        auto m = st.m * st.text * Matrix{st.textScale, 0, 0, -1, 0, st.rise};
        if (st.mode!=3 && st.mode!=7) page.add("<text fill=\"" + st.fill + "\" font-size=\"" + fmt(std::abs(st.font)) + "\" opacity=\"" + fmt(st.ca) +
                 "\"" + m.svg() + ">" + escaped(readable) + "</text>");
        st.text = st.text * Matrix{1, 0, 0, 1, (.55 * st.font + st.charSpace) * count * st.textScale, 0};
    };
    auto show=[&](S s){
        auto mask=std::exchange(st.mask,0u);
        beginMask(mask);drawText(s);endMask(mask);
        st.mask=mask;
    };
    bool ps = file == nullptr;
    while (true) {
        auto op = token(input);
        if (op.empty())
            break;
        charge(tokens, 1);
        check(path.size() <= 2u << 20);
        if (!(ps && (op == ".setopacityalpha" || op == ".setfillconstantalpha" || op == ".setstrokeconstantalpha")) && (digit(op[0]) || S("/.[(<{+-").find(op[0]) != S::npos)) {
            if (args.size() >= 256)
                args.clear();
            args.push_back(op);
            continue;
        }
        charge(steps, 1);
        if (ps && op == "def" && args.size() >= 2 && args.front().starts_with('/') && args.back().starts_with('{')) {
            auto q = content(args.back());
            auto t = token(q);
            if (!t.empty() && t.size() <= 40 && token(q).empty() && aliases.size() < 4096)
                aliases[args.front().substr(1)] = t;
        } else if (ps && aliases.contains(op))
            op = aliases[op];
        if (ps && (op == "bind" || op == "readonly" || op == "exch" || op == "findfont" || op == "dup"))
            continue;
        auto setColor = [&](Str col, bool stroke) {
            if (ps || stroke)
                st.stroke = col;
            if (ps || !stroke)
                st.fill = col;
        };
        if (op == "q" || op == "gsave" || op == "u") {
            check(stack.size() < 128);
            stack.push_back(st);
        } else if (op == "Q" || op == "grestore" || op == "U") {
            if (!stack.empty()) {
                closeClips(stack.back().clipDepth);
                st = stack.back();
                stack.pop_back();
            }
        } else if (op == "gs" && file && !args.empty()) {
            charge(budget, resources.size());
            auto states = file->get(fieldOf(resources, "/ExtGState"));
            charge(budget, states.size());
            auto params = file->get(fieldOf(states, args.back()));
            charge(budget, params.size());
            st.ca = std::clamp(num(file->get(fieldOf(params, "/ca")), st.ca), 0., 1.);
            st.CA = std::clamp(num(file->get(fieldOf(params, "/CA")), st.CA), 0., 1.);
            auto mask=fieldOf(params,"/SMask");
            if(!mask.empty())st.mask=softMask(file->get(mask),resources,st,depth);
        } else if (page.detailed && (op == "W" || op == "W*" || op == "clip" || op == "eoclip") &&
                   path.find_first_of("LCHV") != Str::npos) {
            check(st.clipDepth < 32);
            page.add(page.clip(path, st.m, op == "W*" || op == "eoclip"));
            ++st.clipDepth;
        } else if (ps && op == ".setopacityalpha" && !args.empty())
            st.ca = st.CA = std::clamp(v(1),0.,1.);
        else if (ps && op == ".setfillconstantalpha" && !args.empty())st.ca=std::clamp(v(1),0.,1.);
        else if (ps && op == ".setstrokeconstantalpha" && !args.empty())st.CA=std::clamp(v(1),0.,1.);
        else if (ps && op == "shfill" && page.detailed && !args.empty()&&args.back().starts_with("<<"))
            shading(args.back(),{},st);
        else if (op == "cm" && args.size() >= 6)
            st.m = st.m * Matrix{v(6), v(5), v(4), v(3), v(2), v(1)};
        else if (op == "translate")
            st.m = st.m * Matrix{1, 0, 0, 1, v(2), v(1)};
        else if (op == "scale")
            st.m = st.m * Matrix{v(2), 0, 0, v(1)};
        else if (op == "rotate") {
            double a = v(1) * .0174532925199433;
            st.m = st.m * Matrix{cos(a), sin(a), -sin(a), cos(a)};
        } else if (op == "concat" && !args.empty())
            st.m = st.m * matrix(array(args.back()));
        else if (op == "sh" && file && page.detailed && !args.empty()){
            beginMask(st.mask);
            shading(args.back(),resources,st);
            endMask(st.mask);
        }
        else if ((op == "d" || op == "setdash") && args.size()>=2) {
            st.dash.clear();
            auto pattern=array(args[args.size()-2]);
            Str lengths;
            unsigned count=0;
            double cycle=0;
            for(auto item=token(pattern);!item.empty();item=token(pattern)){
                auto n=num(item,-1);
                if(++count>32||n<0||n>=1e7){lengths.clear();break;}
                if(count>1)lengths+=' ';
                lengths+=fmt(n);
                cycle+=n;
            }
            if(!lengths.empty()&&cycle>=.01)
                st.dash=" stroke-dasharray=\""+lengths+"\" stroke-dashoffset=\""+fmt(v(1))+"\"";
        } else if (op == "w" || op == "setlinewidth")
            st.width = std::max(.1, v(1));
        else if (op == "rg" || op == "RG" || op == "setrgbcolor" || op == "Xa" || op == "XA")
            setColor(hexColor(v(3), v(2), v(1)), op == "RG" || op == "XA");
        else if(ps&&op=="sethsbcolor"){
            const double h=6*(v(3)-std::floor(v(3))),sat=std::clamp(v(2),0.,1.);
            auto channel=[&](double k){
                return v(1)*(1-sat*std::clamp(2-std::abs(std::fmod(h+k,6.)-3),0.,1.));
            };
            setColor(hexColor(channel(0),channel(4),channel(2)),false);
        }
        else if (op == "k" || op == "K" || op == "setcmykcolor")
            setColor(cmyk(v(4), v(3), v(2), v(1)), op == "K");
        else if (op == "g" || op == "G" || op == "setgray")
            setColor(hexColor(v(1), v(1), v(1)), op == "G");
        else if ((op == "cs" || op == "CS") && !args.empty()) {
            (op == "cs" ? st.spot : st.strokeSpot) = separation(resources, args.back());
        } else if (op == "sc" || op == "SC" || op == "scn" || op == "SCN") {
            if (args.size() == 4)
                setColor(cmyk(v(4), v(3), v(2), v(1)), op[0] == 'S');
            if (args.size() == 3)
                setColor(hexColor(v(3), v(2), v(1)), op[0] == 'S');
            if (args.size() == 1)
                setColor(tint(op[0] == 'S' ? st.strokeSpot : st.spot, v(1)), op[0] == 'S');
        } else if (op == "m" || op == "moveto") {
            point("M", v(2), v(1));
            if (ps)
                st.text = Matrix{1, 0, 0, 1, x, y};
        } else if (op == "l" || op == "L" || op == "lineto")
            point(path.empty() ? "M" : "L", v(2), v(1));
        else if (op == "rlineto" || op == "rmoveto") {
            point(op == "rlineto" ? "L" : "M", x + v(2), y + v(1));
            if(ps&&op=="rmoveto")st.text=Matrix{1,0,0,1,x,y};
        }else if(ps&&op=="rcurveto"&&args.size()>=6&&!path.empty()){
            double u=x,t=y;
            point("C",u+v(6),t+v(5));
            point("",u+v(4),t+v(3));
            point("",u+v(2),t+v(1));
        }
        else if (op == "c" || op == "C" || op == "curveto" || op == "v" || op == "V" || op == "y" || op == "Y") {
            bool a = op == "v" || op == "V", b = op == "y" || op == "Y";
            if (!path.empty()) {
                point("C", a ? x : v(b ? 4 : 6), a ? y : v(b ? 3 : 5));
                point("", v(b ? 2 : 4), v(b ? 1 : 3));
                point("", v(2), v(1));
            }
        } else if (op == "h" || op == "closepath") {
            if (!path.empty())
                path += 'Z';
        } else if (op == "n" || op == "newpath")
            path.clear();
        else if (op == "BT") {
            st.text = {};
            st.line = {};
        } else if (op == "Tf" || op == "scalefont" || (ps && op=="selectfont")) {
            st.font = v(1);
            if (args.size() >= 2)
                st.fontKey = args[args.size() - 2];
        } else if (op == "Tr")
            st.mode = U(std::clamp(v(1), 0., 7.));
        else if (op == "Ts")
            st.rise = v(1);
        else if (op == "Tz")
            st.textScale = v(1) / 100.;
        else if (op == "Tc")
            st.charSpace = v(1);
        else if (op == "Tw")
            st.wordSpace = v(1);
        else if (op == "Tm")
            st.line = st.text = Matrix{v(6), v(5), v(4), v(3), v(2), v(1)};
        else if (op == "Td" || op == "TD") {
            st.line = st.text = st.line * Matrix{1, 0, 0, 1, v(2), v(1)};
            if (op == "TD")
                st.leading = -v(1);
        } else if (op == "TL")
            st.leading = v(1);
        else if (op == "T*")
            st.text = st.line = st.line * Matrix{1, 0, 0, 1, 0, -st.leading};
        else if ((op == "Tj" || op == "show" || op == "'" || op == "\"") && !args.empty()) {
            if (op == "\"" && args.size() >= 3) {
                st.wordSpace = v(3);
                st.charSpace = v(2);
            }
            if (op == "'" || op == "\"")
                st.text = st.line = st.line * Matrix{1, 0, 0, 1, 0, -st.leading};
            show(args.back());
        } else if (op == "TJ" && !args.empty()) {
            auto q = array(args.back());
            while (!q.empty()) {
                auto item = token(q);
                if (item.empty())
                    break;
                charge(steps, 1);
                if (item[0] == '(' || item[0] == '<')
                    show(item);
                else
                    st.text = st.text * Matrix{1, 0, 0, 1, -num(item) * st.font * st.textScale / 1000, 0};
            }
        } else if (op == "Do" && file && !args.empty()){
            auto child=st;
            child.mask=0;
            beginMask(st.mask);
            object(args.back(), resources, child, depth);
            endMask(st.mask);
        }
        else if(op=="BI"&&file){
            beginMask(st.mask);
            try{inlineImage(input,resources,st,depth);}
            catch(const std::runtime_error&){endMask(st.mask);break;}
            endMask(st.mask);
        }
        else if (ps && (op == "arc" || op == "arcn") && args.size() >= 5) {
            double start = v(2), end = v(1), r = v(3);
            double range = std::clamp(end - start, -360., 360.);
            if (op == "arc" && range < 0)
                range += 360;
            if (op == "arcn" && range > 0)
                range -= 360;
            for (int j = 0; j <= 64; j++) {
                double a = (start + range * j / 64) * .0174532925199433;
                point(path.empty() ? "M" : "L", v(5) + r * cos(a), v(4) + r * sin(a));
            }
        } else {
            bool rectClip = ps && op == "rectclip" && args.size() >= 4;
            if (op == "re" || op == "rectfill" || op == "rectstroke" || rectClip) {
                if (rectClip) path.clear();
                point("M", v(4), v(3));
                point("L", v(4) + v(2), v(3));
                point("L", v(4) + v(2), v(3) + v(1));
                point("L", v(4), v(3) + v(1));
                path += 'Z';
                if (rectClip) {
                    if (page.detailed) {
                        check(st.clipDepth < 32);
                        page.add(page.clip(path, st.m, false));
                        ++st.clipDepth;
                    }
                    path.clear();
                }
            }
            bool both = op == "B" || op == "b" || op == "B*" || op == "b*";
            bool fill =
                both || op == "f" || op == "F" || op == "f*" || op == "fill" || op == "eofill" || op == "rectfill";
            bool stroke = both || op == "s" || op == "S" || op == "stroke" || op == "rectstroke";
            if ((fill || stroke) && !path.empty()) {
                if (op == "s" || op == "b" || op == "b*")
                    path += 'Z';
                // The control hull contains the full cubic path. Only
                // cull fills. Stroke joins and caps can protrude beyond it.
                beginMask(st.mask);
                auto tag="<path d=\"" + path + "\" fill=\"" + (fill ? st.fill : "none") + "\" fill-rule=\"" +
                         ((op.ends_with('*') || op == "eofill") ? "evenodd" : "nonzero") + "\" stroke=\"" +
                         (stroke ? st.stroke : "none") + "\" stroke-width=\"" + fmt(st.width) + "\" fill-opacity=\"" +
                         fmt(st.ca) + "\" stroke-opacity=\"" + fmt(st.CA) + "\"" + (stroke ? st.dash : Str{}) + st.m.svg() + "/>";
                if(stroke||bounds.left>bounds.right)page.add(std::move(tag));
                else{
                    SvgPage::TextRun run;
                    const auto& m=st.m;
                    for(double a:{bounds.left,bounds.right})for(double b:{bounds.top,bounds.bottom}){
                        auto u=m.a*a+m.c*b+m.e,v=m.b*a+m.d*b+m.f;
                        auto dx=1e-7*(1+std::abs(m.a*a)+std::abs(m.c*b)+std::abs(m.e));
                        auto dy=1e-7*(1+std::abs(m.b*a)+std::abs(m.d*b)+std::abs(m.f));
                        run.left=std::min(run.left,u-dx);run.right=std::max(run.right,u+dx);
                        run.top=std::min(run.top,v-dy);run.bottom=std::max(run.bottom,v+dy);
                    }
                    page.addText(std::move(tag),run);
                }
                endMask(st.mask);
                path.clear();
            }
        }
        args.clear();
    }
    closeClips(initialClips);
}
static double pageScale(const Sheet& s) {
    return overviewScale(s.w,s.h,2*s.units);
}
static ExtraImageInfo geometry(S label, const Sheet &s) {
    auto scale=pageScale(s);
    U w=roundSize(s.w*scale), h=roundSize(s.h*scale);
    dimensions(w,h);
    if(s.turn&1)std::swap(w,h);
    return {label,w,h};
}
static State initial(const Sheet &s) {
    State st;
    auto k=pageScale(s);
    st.m = {k,0,0,-k,-k*s.l,k*(s.b+s.h)};
    if(s.turn==1)st.m=Matrix{0,1,-1,0,s.h*k,0}*st.m;
    if(s.turn==2)st.m=Matrix{-1,0,0,-1,s.w*k,s.h*k}*st.m;
    if(s.turn==3)st.m=Matrix{0,-1,1,0,0,s.w*k}*st.m;
    return st;
}
// Only normal appearance streams from this PDF. Ignore actions, scripts,
// external resources, hidden annotations and interactive state changes.
static void appearances(Paint &painter, const Sheet &sheet) {
    auto &file = *painter.file;
    auto read = [&](S key) {
        S value = file.get(key);
        charge(painter.budget, value.size());
        return value;
    };
    auto entries = array(read(sheet.annotations));
    for (U count = 0; !entries.empty() && count < 512; ++count) {
        auto key = value(entries);
        if (key.empty())
            break;
        auto annotation = read(key);
        if (integer(fieldOf(annotation, "/F")) & (1 | 2 | 32))
            continue;
        auto appearance = read(fieldOf(annotation, "/AP"));
        auto normal = fieldOf(appearance, "/N");
        auto state = fieldOf(annotation, "/AS");
        if (!state.empty() && fieldOf(read(normal), "/Subtype") != "/Form")
            normal = fieldOf(read(normal), state);
        auto id = ref(normal);
        auto it = file.objects.find(id);
        if (!id || it == file.objects.end())
            continue;
        auto form = it->second;
        charge(painter.budget, form.dict.size());
        if (form.stream.empty() || fieldOf(form.dict, "/Subtype") != "/Form")
            continue;
        auto rect = values(array(read(fieldOf(annotation, "/Rect"))));
        auto box = values(array(read(fieldOf(form.dict, "/BBox"))));
        if (rect.size() != 4 || box.size() != 4)
            continue;
        auto transform = matrix(array(read(fieldOf(form.dict, "/Matrix"))));
        double left = 1e100, top = 1e100, right = -1e100, bottom = -1e100;
        for (double x : {box[0], box[2]})
            for (double y : {box[1], box[3]}) {
                double u = transform.a * x + transform.c * y + transform.e,
                       v = transform.b * x + transform.d * y + transform.f;
                left = std::min(u, left);
                right = std::max(u, right);
                top = std::min(v, top);
                bottom = std::max(v, bottom);
            }
        if (right <= left || bottom <= top || rect[2] <= rect[0] || rect[3] <= rect[1])
            continue;
        double sx = (rect[2] - rect[0]) / (right - left), sy = (rect[3] - rect[1]) / (bottom - top);
        State st = initial(sheet);
        st.m = st.m * Matrix{sx, 0, 0, sy, rect[0] - left * sx, rect[1] - top * sy} * transform;
        auto data = File::data(form, painter.budget);
        auto res = read(fieldOf(form.dict, "/Resources"));
        painter.paint(view(data), res.empty() ? sheet.resources : res, st, 1);
    }
}
// Some page generators leave only nested save/transform/restore commands
// on a blank verso. Never treat an unknown drawing command as an empty page.
static bool emptySheet(S input) {
    if (input.size() > (64u << 10)) return false;
    U depth = 0, operands = 0;
    while (!input.empty()) {
        S t = token(input);
        if (t.empty()) break;
        if (t == "q") {
            if (operands || depth == 128) return false;
            ++depth;
        } else if (t == "Q") {
            if (operands || !depth) return false;
            --depth;
        } else if (t == "cm") {
            if (operands != 6) return false;
            operands = 0;
        } else {
            if (++operands > 6 || t.size() > 64) return false;
            if (t.front() == '+' || t.front() == '-') t.remove_prefix(1);
            bool dot = false, number = false;
            for (char c : t) {
                if (digit(c)) number = true;
                else if (c == '.' && !dot) dot = true;
                else return false;
            }
            if (!number) return false;
        }
    }
    return !depth && !operands;
}
static Scene pdf(S data) {
    auto file = std::make_shared<File>(data);
    // A multi-page book may include illustrations created with Illustrator.
    S label = file->pages.size()==1 && data.find("Adobe Illustrator") != S::npos ? "AI" : "PDF";
    Scene scene{geometry(label, file->pages[0])};
    scene.pages = U(file->pages.size());
    scene.preview = true;
    setDocument(scene, [file, label](U i, U edge, bool detailed) {
        auto sheet = file->pages.at(i);
        if (sheet.missing) throw MissingSheet();
        auto info = geometry(label, sheet);
        Page out(info.width, info.height, edge, detailed);
        Paint p{out, file.get()};
        auto contents = sheet.body;
        auto resolved = file->get(contents);
        if (resolved.starts_with('['))
            contents = array(resolved);
        Str buffer;
        bool lost=false;
        while (!contents.empty()) {
            auto t = value(contents);
            if (t.empty())
                break;
            auto id = ref(t);
            if (!id || !file->objects.contains(id)) {
                if (buffer.empty() && contents.find_first_not_of(" \r\n\t")==S::npos) throw MissingSheet();
                lost=true;
                continue;
            }
            Bytes v;
            try { v=File::data(file->objects.at(id),p.budget); }
            catch (const std::runtime_error &) {
                if (buffer.empty() && contents.find_first_not_of(" \r\n\t")==S::npos) throw;
                lost=true;
                continue;
            }
            check(buffer.size() + v.size() < 32u << 20);
            buffer += view(v);
            buffer += ' ';
        }
        p.paint(buffer, sheet.resources, initial(sheet));
        if (!lost && !out.painted && (buffer.find_first_not_of(" \t\r\n\f") == Str::npos ||
                                      (file->pages.size() > 1 && emptySheet(buffer))))
            out.painted = true;
        if (detailed && !sheet.annotations.empty())
            appearances(p, sheet);
        return out.finish();
    });
    return scene;
}
} // namespace printing
static bool postscriptFragment(S s) noexcept {
    if (s.size() < 24 || !(s.starts_with("gsave") || s.starts_with("newpath") || s.starts_with("100 ") ||
                           s.starts_with("300 ") || s.starts_with("%%") || s.starts_with('/')))
        return false;
    auto head = s.substr(0, 4096);
    if (head.find("moveto") == S::npos && head.find("setlinewidth") == S::npos && head.find("setrgbcolor") == S::npos)
        return false;
    for (auto c : head)
        if ((static_cast<unsigned char>(c) < 32 && c != '\n' && c != '\r' && c != '\t') ||
            static_cast<unsigned char>(c) > 126)
            return false;
    return head.find("showpage") != S::npos || head.find("lineto") != S::npos || head.find("stroke") != S::npos;
}
static Scene printDocument(B b) {
    using namespace printing;
    if (b[0] == 197)
        b = slice(b, le(b, 4), le(b, 8));
    S s = view(b);
    if (s.starts_with("%PDF-"))
        return pdf(s);
    check(s.starts_with("%!") || postscriptFragment(s));
    S label = s.find("Adobe Illustrator") != S::npos ? "AI" : s.substr(0, 256).find("EPSF") != S::npos ? "EPS" : "PS";
    Sheet sheet;
    for (S marker : {S("%%HiResBoundingBox:"), S("%%BoundingBox:")}) {
        auto box = s.find(marker);
        if (box == S::npos)
            continue;
        auto line = [&](size_t offset) {
            auto q = s.substr(offset + marker.size());
            return q.substr(0, q.find_first_of("\r\n"));
        };
        auto q = line(box);
        if (q.find("(atend)") != S::npos)
            q = line(s.rfind(marker));
        if (q.size() > 256 || q.find('(') != S::npos)
            continue;
        auto v = values(q);
        if (v.size() == 4 && v[2] > v[0] && v[3] > v[1]) {
            sheet.l = v[0];
            sheet.b = v[1];
            sheet.w = v[2] - v[0];
            sheet.h = v[3] - v[1];
            break;
        }
    }
    auto begin = s.find("%%EndProlog");
    S prolog;
    if (begin != S::npos) {
        prolog = s.substr(0, begin);
        s.remove_prefix(begin);
    }
    std::vector<S> sheets;
    size_t pos = 0;
    for (;;) {
        auto next=s.find("%%Page:",pos+1);
        while(next!=S::npos&&s[next-1]!='\n'&&s[next-1]!='\r')next=s.find("%%Page:",next+7);
        if(next==S::npos)break;
        if(pos)sheets.push_back(s.substr(pos,next-pos));
        else if(prolog.empty())prolog=s.substr(0,next);
        pos=next;
        check(sheets.size() < 4096);
    }
    // Without DSC page records, only top-level showpage ends a sheet.
    // token() consumes procedures, strings and comments as a unit.
    const bool structured=pos!=0;
    if(!pos&&s.find("showpage")!=S::npos&&s.size()<=32u*1024*1024){
        S q=s;
        try{
            for(U i=0;i<2000000&&!q.empty();++i){
                S op=token(q);
                if(op!="showpage")continue;
                size_t end=s.size()-q.size();
                sheets.push_back(s.substr(pos,end-pos));
                pos=end;
                if(sheets.size()>=4096)break;
            }
        }catch(const std::runtime_error&){ /* retain complete sheets */ }
        if(!sheets.empty()&&prolog.empty())prolog=sheets.front();
    }
    if(sheets.empty()||structured)sheets.push_back(s.substr(pos));
    Scene scene{geometry(label, sheet)};
    scene.preview = true;
    scene.pages = U(sheets.size());
    setDocument(scene, [sheet, prolog, sheets = std::move(sheets), info = scene.info](U i, U edge, bool detailed) {
        Page out(info.width, info.height, edge, detailed);
        Paint p{out, nullptr};
        p.paint(sheets.at(i), prolog, initial(sheet));
        return out.finish();
    });
    return scene;
}
