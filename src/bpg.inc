// BPG stores only the variable SPS fields. Expand them into the same
// picture structures as HEIF, without constructing an intermediate file.
HevcPicture bpgHeader(Cursor &r, U w, U h, U depth, U chroma) {
    auto header = r.take(r.var());
    check(!header.empty() && header.size() <= 4096);
    HevcBits bits(header);
    HevcPicture pic;
    auto &core = pic.sps.core;
    auto &s = core.prefix;
    pic.vps.prefix.sublayers = pic.vps.prefix.layers = 1;
    s.ptl.general.idc = 4;
    s.sublayers = 1;
    s.chroma = chroma;
    s.luma_depth = s.chroma_depth = depth;
    s.poc_bits = 8;
    s.ordering.push_back({0, 0, 0});
    core.amp = core.temporal_mvp = true;
    auto field = [&]() {
        U n = bits.ue();
        check(n <= 6);
        return n;
    };
    s.min_cb_log2 = 3 + field();
    s.ctb_log2 = s.min_cb_log2 + field();
    s.min_tb_log2 = 2 + field();
    s.max_tb_log2 = s.min_tb_log2 + field();
    s.inter_depth = s.intra_depth = field();
    check(s.ctb_log2 >= 4 && s.ctb_log2 <= 6 && s.min_tb_log2 < s.min_cb_log2 && s.max_tb_log2 <= 5 &&
          s.max_tb_log2 <= s.ctb_log2 && s.intra_depth <= s.ctb_log2 - s.min_tb_log2);
    core.sao = bits.flag();
    check(!bits.flag());
    core.strong_smoothing = bits.flag();
    if (bits.flag()) {
        bool range = bits.flag();
        check(!bits.read(7));
        if (range) {
            pic.sps.range_extension = true;
            pic.sps.range_flags = bits.read(9);
        }
    }
    U mask = (1u << s.min_cb_log2) - 1;
    s.width = s.display_width = (w + mask) & ~mask;
    s.height = s.display_height = (h + mask) & ~mask;
    U ctb = 1u << s.ctb_log2;
    pic.ctb_width = (s.width + ctb - 1) / ctb;
    pic.ctb_height = (s.height + ctb - 1) / ctb;
    return pic;
}
void bpg(B b, Output &o, std::array<HevcPrevious,2>* history=nullptr,bool materialize=true) {
    Cursor r{b, 4};
    U flags = r.word(1), options = r.word(1), format = flags >> 5, depth = 8 + (flags & 15), color = options >> 4;
    bool alpha = (flags & 16) || (options & 4);
    U w = r.var(), h = r.var(), length = r.var();
    check(format <= 5 && (depth == 8 || depth == 10 || depth == 12) && color <= 4 && (format || !color) &&
          w <= 30000 && h <= 30000);
    if (!o.init("BPG", w, h))
        return;
    if (options & 8)
        r.take(r.var());
    Cursor src{r.take(length ? length : r.left())};
    HevcPicture layers[2];
    if (alpha)
        layers[1] = bpgHeader(src, w, h, depth, 0);
    layers[0] = bpgHeader(src, w, h, depth, format > 3 ? format - 3 : format);
    bool pps[2]{};
    for (U index = 0; src.left(); ++index) {
        check(index < 4096 && src.left() >= 2);
        size_t end = src.pos + 2;
        while (end + 3 <= src.b.size() && !(src.b[end] == 0 && src.b[end + 1] == 0 && src.b[end + 2] == 1))
            ++end;
        bool more = end + 3 <= src.b.size();
        if (!more)
            end = src.b.size();
        auto raw = src.take(end - src.pos);
        if (more)
            src.take(3);
        while (raw.size() > 2 && !raw.back())
            raw = raw.first(raw.size() - 1);
        auto n = decode_hevc_nal(raw);
        U k = n.layer_id;
        check(k <= U(alpha));
        n.layer_id = 0;
        auto &pic = layers[k];
        if (n.type == 34) {
            if (!pic.slices.empty() && (options & 1))
                break;
            pic.pps = parse_hevc_pps(n, pic.sps.core);
            pps[k] = true;
        } else if (n.type <= 31) {
            if (!pic.slices.empty() && (options & 1) && !n.rbsp.empty() && (n.rbsp[0] & 128))
                break;
            check(pps[k] && (n.type == 19 || n.type == 20 || n.type==21 || (history && n.type<=1)) && !pic.pps.tiles);
            auto sliceHeader = parse_hevc_idr_slice(n, pic.sps.core, pic.pps,history!=nullptr||n.type==21);
            U start = sliceHeader.address;
            check(start < pic.ctb_width * pic.ctb_height &&
                  (pic.slices.empty() ? start == 0 : start > pic.slices.back().first_ctb_ts));
            if (!pic.slices.empty())
                pic.slices.back().end_ctb_ts = start;
            pic.slices.push_back({std::move(n), std::move(sliceHeader), start, pic.ctb_width * pic.ctb_height});
        } else
            check(n.type == 39 || n.type == 40 || n.type == 35 || n.type == 36 || n.type == 37 || n.type == 38);
    }
    check(!layers[0].slices.empty() && (!alpha || !layers[1].slices.empty()));
    constexpr U matrices[] = {5, 0, 8, 1, 9};
    HevcColorConfig cfg;
    cfg.matrix = matrices[color];
    cfg.full_range = !(options & 2);
    cfg.location = format == 1 || format == 2 ? 1 : 0;
    std::array<HevcPrevious,2> first;
    auto& references=history?*history:first;
    references[0].decode(layers[0]);
    if(alpha)references[1].decode(layers[1]);
    // Intermediate references during random access never need display
    // conversion. Keep reconstructed colour and alpha at source precision.
    if(!materialize)return;
    o.im=hevc_to_bgra(references[0].image,cfg,o.edge?2:4);
    if (w != o.im.width || h != o.im.height) {
        for (U y = 1; y < h; ++y)
            std::memmove(o.im.pixels.data() + size_t(y) * w * 4, o.im.pixels.data() + size_t(y) * o.im.width * 4,
                         size_t(w) * 4);
        o.im.pixels.resize(size_t(w) * h * 4);
        o.im.width = w;
        o.im.height = h;
    }
    if (alpha) {
        auto &a=references[1].image.planes[0];
        for (U y = 0; y < h; ++y)
            for (U x = 0; x < w; ++x) {
                auto dst = o.im.pixels.data() + 4 * (size_t(y) * w + x);
                U v = scale(a.samples[size_t(y) * a.width + x], (1u << depth) - 1);
                if ((flags & 16) != 0) {
                    dst[3] = byte(v);
                    if ((options & 4) && v)
                        for (U c = 0; c < 3; ++c)
                            dst[c] = byte(std::min(255u, (dst[c] * 255u + v / 2) / v));
                } else
                    for (U c = 0; c < 3; ++c)
                        dst[c] = byte((dst[c] * v + 127) / 255);
            }
    }
}

// BPG extension 5 defines the time base. Keep only spans for coded
// pictures, including the active PPS for each colour/opacity plane. Do not
// decode any following slices for shell requests. Playback retains one reference per layer.
Scene bpgSequence(B b) {
    Output header{{}, {}, false, 0};
    bpg(b, header);
    Scene poster{header.info};
    poster.preview = true;
    poster.draw = [b](unsigned, unsigned edge) { return decode_extra(b, edge); };
    Cursor r{b, 6};
    r.var();
    r.var();
    size_t dims = r.pos;
    U length = r.var(), loops = 0, num = 0, den = 0;
    if (!(b[5] & 8))
        return poster;
    Cursor ext{r.take(r.var())};
    for (unsigned count = 0; ext.left(); ++count) {
        check(count < 4096);
        U tag = ext.var();
        Cursor data{ext.take(ext.var())};
        if (tag == 5) {
            loops = data.var();
            num = data.var();
            den = data.var();
        }
    }
    if (!num || !den || num > 65535 || den > 65535)
        return poster;
    bool alpha = (b[4] & 16) || (b[5] & 4);
    Cursor stream{r.take(length ? length : r.left())};
    if (alpha)
        stream.take(stream.var());
    stream.take(stream.var());
    B sps = stream.b.first(stream.pos);
    struct Picture {
        std::array<B, 2> pps{};
        std::vector<B> slices;
        unsigned started{},periods=1;
        bool predicted=false;
        unsigned nonReference{};
        std::array<unsigned,2> types{255,255};
    };
    auto frames = std::make_shared<std::vector<Picture>>();
    std::array<B, 2> pps{};
    unsigned complete = alpha ? 3 : 1, pending=0;
    for (unsigned n = 0; stream.left(); ++n) {
        if (n >= 65536 || stream.left() < 3)
            return poster;
        size_t end = stream.pos + 2;
        while (end + 3 <= stream.b.size() &&
               !(stream.b[end] == 0 && stream.b[end + 1] == 0 && stream.b[end + 2] == 1))
            ++end;
        bool more = end + 3 <= stream.b.size();
        B nal = stream.take(more ? end - stream.pos : stream.left());
        if (more)
            stream.take(3);
        U type = (nal[0] >> 1) & 63, layer = ((nal[0] & 1) << 5) | (nal[1] >> 3);
        if (layer > U(alpha))
            return poster;
        if(type==39 && !layer){
            // BPG prefix SEI 257 applies to the next colour frame only.
            // Read the unescaped RBSP, including extended type and length.
            if(nal.size()>(1u<<20))return poster;
            while(nal.size()>2&&!nal.back())nal=nal.first(nal.size()-1);
            auto unit=decode_hevc_nal(nal);
            Cursor sei{unit.rbsp};
            auto field=[&]{
                U value=0;
                for(;;){
                    U n=sei.word(1);
                    value+=n;
                    if(n<255)return value;
                }
            };
            while(sei.left()>1){
                auto tag=field();
                auto payload=sei.take(field());
                if(tag==257){
                    if(payload.size()!=2 || pending)return poster;
                    pending=U(payload[0])*256+payload[1];
                    if(!pending)return poster;
                }
            }
        }
        if (type == 34)
            pps[layer] = nal;
        if (type > 31)
            continue;
        if ((type != 19 && type != 20 && type != 21 && type>1) || nal.size() < 3 || pps[layer].empty())
            return poster;
        U bit = 1u << layer;
        if (nal[2] & 128) {
            if (frames->empty() || frames->back().started == complete) {
                if (frames->size() >= 4096)
                    return poster;
                frames->emplace_back();
            }
            if (frames->back().started & bit)
                return poster;
            if(!layer && pending){
                frames->back().periods=pending;
                pending=0;
            }
            frames->back().started |= bit;
            frames->back().pps[layer] = pps[layer];
        }
        if (frames->empty() || !(frames->back().started & bit))
            return poster;
        // CRA is a clean random access point for the supported low-delay
        // stream. Leading pictures and mixed NAL types are not accepted.
        auto& previousType=frames->back().types[layer];
        if(previousType!=255 && previousType!=type)return poster;
        previousType=type;
        // TRAIL_N may predict from the preceding reference just like
        // TRAIL_R, but cannot itself seed another predictive access unit.
        if(type<=1){
            if(frames->size()>1&&(frames->at(frames->size()-2).nonReference&bit))return poster;
            if(!type)frames->back().nonReference|=bit;
            if(frames->size()==1 || uint64_t(header.info.width)*header.info.height>(16u<<20))return poster;
            frames->back().predicted=true;
        }
        frames->back().slices.push_back(nal);
    }
    if (frames->size() < 2 || frames->back().started != complete)
        return poster;
    Scene scene{header.info, unsigned(frames->size()), loops};
    std::vector<unsigned> delays;
    uint64_t carry=den/2;
    for(const auto& pic:*frames){
        const uint64_t ticks=uint64_t(num)*pic.periods;
        const auto ms=ticks*1000+carry;
        carry=ms%den;
        delays.push_back(unsigned(std::clamp<uint64_t>(ms/den,1,3600000)));
        scene.durationNS.push_back(std::clamp<uint64_t>((ticks*1000000000+den/2)/den,1000000,3600000000000ULL));
    }
    scene.delay=[delays=std::move(delays)](unsigned i){return delays.at(i);};
    // References contain filtered samples before colour conversion,
    // display cropping or alpha compositing. Seeking restarts at the nearest IDR or CRA.
    struct Chain {
        std::array<HevcPrevious,2> layers;
        std::vector<byte> packet;
        unsigned next{};
    };
    auto ref=std::make_shared<Chain>();
    auto decode=[b,dims,sps](const Picture& pic,Chain& state,bool materialize) {

        size_t capacity=dims+1+sps.size()+pic.pps[0].size()+pic.pps[1].size()+6;
        for(auto nal:pic.slices)capacity+=nal.size()+3;
        // Only one access unit is submitted at a time. References own
        // reconstructed samples, never views of this transient packet.
        auto& file=state.packet;
        file.clear();
        file.reserve(capacity);
        file.insert(file.end(),b.begin(),b.begin()+dims);
        file[5] &= 0xf6;
        file.push_back(0);
        file.insert(file.end(), sps.begin(), sps.end());
        bool first = true;
        auto push = [&](B part) {
            if (!first)
                file.insert(file.end(), {0, 0, 1});
            first = false;
            file.insert(file.end(), part.begin(), part.end());
        };
        if (!pic.pps[1].empty())
            push(pic.pps[1]);
        push(pic.pps[0]);
        for (auto nal : pic.slices)
            push(nal);
        Output out{{},{},true,0};
        bpg(file,out,&state.layers,materialize);
        if(file.capacity()>(2u<<20))std::vector<byte>().swap(file);
        return std::move(out.im);
    };
    scene.draw=[frames,b,decode,ref](unsigned i,unsigned edge){
        if(!i && edge)return decode_extra(b,edge);
        check(i<frames->size());
        auto& state=*ref;
        if(i!=state.next){
            state.next=i;
            while(state.next && frames->at(state.next).predicted)--state.next;
        }
        Image im;
        try{
            do{
                im=decode(frames->at(state.next),state,state.next==i);
            }while(++state.next<=i);
        }catch(...){
            state={};
            throw;
        }
        return im;
    };
    return scene;
}
