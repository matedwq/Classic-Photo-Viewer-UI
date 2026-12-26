// Bounded palette animation readers. Only retain the preceding canvas(es).
using Swatch = std::array<uint8_t, 4>;
struct Packet {
    B bytes;
    unsigned get(unsigned n = 1) {
        auto v = le(bytes, 0, n);
        bytes = bytes.subspan(n);
        return v;
    }
    unsigned big(unsigned n) {
        unsigned v = 0;
        while (n--)
            v = (v << 8) | get();
        return v;
    }
};
static bool flic_signature(B b) {
    return b.size() >= 128 && b[5] == 175 && (b[4] == 17 || b[4] == 18) && le(b, 0) >= 128 &&
           le(b, 0) <= b.size() && le(b, 6, 2) > 0;
}
struct Flic {
    unsigned w, h, depth, index = 0;
    V pixels;
    std::array<Swatch, 256> palette{};
    std::vector<B> frames;
    std::vector<unsigned> times;
    explicit Flic(B b) {
        w = le(b, 8, 2);
        h = le(b, 10, 2);
        dimensions(w, h);
        depth = le(b, 12, 2);
        require(depth==0||depth==8||depth==15||depth==16||depth==24);
        bytesPerPixel=(depth+7)/8;
        if(!bytesPerPixel)bytesPerPixel=1;
        unsigned count = le(b, 6, 2), speed = le(b, 16, b[4] == 17 ? 2 : 4);
        if (!speed)
            speed = b[4] == 17 ? 5 : 70;
        require(speed <= 3600000);
        size_t pos = 128;
        for (unsigned i = 0; frames.size() < count; i++) {
            require(i <= count + 128);
            auto size = le(b, pos);
            require(size >= 16);
            B block = slice(b, pos, size);
            pos += size;
            unsigned tag = le(block, 4, 2);
            if (tag == 0xf100)
                continue;
            require(tag == 0xf1fa);
            unsigned delay = speed;
            if (b[4] == 17) {
                auto ticks = [&](uint64_t n) { return (n * speed * 1000 + 35) / 70; };
                delay = unsigned(ticks(frames.size() + 1) - ticks(frames.size()));
            } else if (auto local = le(block, 8, 2))
                delay = local;
            frames.push_back(block);
            times.push_back(delay);
        }
    }
    unsigned bytesPerPixel=1;
    void packed(Packet data,unsigned op){
        const unsigned stride=w*bytesPerPixel;
        if(op==16||op==26){
            // DTA_COPY may pad odd-width scanlines to a word or DWORD.
            auto pitch=data.bytes.size()/h;
            if(pitch<stride||pitch>stride+3)throw std::runtime_error("FLIC row size");
            for(unsigned y=0;y<h;++y)
                std::copy_n(data.bytes.data()+y*pitch,stride,pixels.data()+y*stride);
            return;
        }
        require(op==15||op==25||op==27);
        const bool delta=op==27;
        const unsigned unit=op==15?1:bytesPerPixel;
        unsigned y=0,rows=delta?data.get(2):h;
        while(rows--){
            unsigned packets=0;
            if(delta){
                packets=data.get(2);
                while(packets&0x8000){
                    y+=65536-packets;
                    require(y<h);
                    packets=data.get(2);
                }
            }else data.get();
            require(y<h);
            unsigned x=0;
            for(unsigned j=0;delta?j<packets:x<stride;++j){
                if(delta)x+=data.get()*unit;
                int n=int(int8_t(data.get()));
                unsigned count=unsigned(std::abs(n))*unit;
                require(n&&x<=stride&&count<=stride-x);
                auto* dst=pixels.data()+size_t(y)*stride+x;
                if(delta?n<0:n>0){
                    for(unsigned k=0;k<unit;++k)dst[k]=uint8_t(data.get());
                    for(unsigned k=unit;k<count;++k)dst[k]=dst[k-unit];
                }else for(unsigned k=0;k<count;++k)dst[k]=uint8_t(data.get());
                x+=count;
            }
            ++y;
        }
    }
    void apply(B block) {
        auto parts = le(block, 6, 2);
        size_t off = 16;
        for (unsigned i = 0; i < parts; i++) {
            unsigned length = le(block, off), op = le(block, off + 4, 2);
            require(length >= 6);
            Packet data{slice(block, off + 6, length - 6)};
            off += length;
            if(bytesPerPixel>1&&op!=13&&op!=18&&op!=0){
                packed(data,op);
                continue;
            }
            if (op == 4 || op == 11) {
                unsigned start = 0;
                for (unsigned p = data.get(2); p; p--) {
                    start += data.get();
                    unsigned n = data.get();
                    if (!n)
                        n = 256;
                    require(start + n <= 256);
                    for (unsigned c = 0; c < n; c++) {
                        auto &entry = palette[start++];
                        for (int j = 2; j >= 0; j--) {
                            auto u = data.get();
                            entry[j] = uint8_t(op == 11 ? (u << 2) | (u >> 4) : u);
                        }
                        entry[3] = 255;
                    }
                }
            } else if (op == 13)
                std::fill(pixels.begin(), pixels.end(), 0);
            else if (op == 16) {
                require(data.bytes.size() >= pixels.size());
                std::copy_n(data.bytes.begin(), pixels.size(), pixels.begin());
            } else if (op == 15 || op == 12 || op == 7) {
                unsigned y = op == 12 ? data.get(2) : 0;
                unsigned rows = op == 15 ? h : data.get(2);
                while (rows--) {
                    unsigned packets = 0;
                    if (op == 7) {
                        for (;;) {
                            auto v = data.get(2);
                            if ((v & 0xc000) == 0xc000)
                                y += 65536 - v;
                            else if ((v & 0xc000) == 0x8000) {
                                require(y < h);
                                pixels[(y + 1) * w - 1] = uint8_t(v);
                            } else {
                                require(v < 0x4000);
                                packets = v;
                                break;
                            }
                            require(y < h);
                        }
                    } else
                        packets = data.get();
                    require(y < h);
                    unsigned x = 0;
                    auto dst = pixels.data() + size_t(y++) * w;
                    for (unsigned j = 0; op == 15 ? x < w : j < packets; j++) {
                        if (op != 15)
                            x += data.get();
                        int run = int8_t(data.get());
                        unsigned step = op == 7 ? 2 : 1, n = unsigned(std::abs(run)) * step;
                        require(x + n <= w && (op != 15 || run));
                        if (!n)
                            continue;
                        if (op == 15 ? run > 0 : run < 0) {
                            auto value = data.get(step);
                            for (unsigned k = 0; k < n; k++)
                                dst[x++] = uint8_t(value >> (8 * (k % step)));
                        } else
                            for (unsigned k = 0; k < n; k++)
                                dst[x++] = uint8_t(data.get());
                    }
                }
            } else
                require(op == 18 || op == 0);
        }
    }
    Image draw(unsigned frame) {
        if (!index || index > frame + 1) {
            index = 0;
            pixels.assign(size_t(w) * h * bytesPerPixel, 0);
            palette.fill({0, 0, 0, 255});
        }
        try {
            while (index <= frame) {
                apply(frames.at(index));
                ++index;
            }
        } catch (...) {
            index = 0;
            throw;
        }
        Image result{w,h,V(size_t(w)*h*4)};
        auto* dst=result.pixels.data();
        for(size_t j=0;j<pixels.size();j+=bytesPerPixel,dst+=4){
            if(bytesPerPixel==1)std::memcpy(dst,palette[pixels[j]].data(),4);
            else if(bytesPerPixel==3){
                std::memcpy(dst,pixels.data()+j,3);dst[3]=255;
            }else{
                const unsigned v=pixels[j]|(unsigned(pixels[j+1])<<8);
                auto five=[](unsigned q){q&=31;return uint8_t((q<<3)|(q>>2));};
                dst[0]=five(v);
                dst[1]=depth==15?five(v>>5):uint8_t(((v>>3)&252)|((v>>9)&3));
                dst[2]=five(v>>(depth==15?10:11));
                dst[3]=255;
            }
        }
        return result;
    }
};
struct Amiga {
    struct Frame {
        B data, cmap;
        unsigned mode = 0, flags = 0, interleave = 0, delay = 0;
    };
    std::vector<Frame> frames;
    unsigned w = 0, h = 0, bits = 0, mask = 0, compression = 0, transparent = 0, display = 0, stride = 0,
             index = 0;
    V planes[2];
    std::array<Swatch, 256> colors{};
    static B chunk(B &b, S &key) {
        key = text(slice(b, 0, 4));
        auto n = be(b, 4);
        auto part = slice(b, 8, n);
        auto used = 8ull + n + (n & 1);
        require(used <= b.size());
        b = b.subspan(size_t(used));
        return part;
    }
    explicit Amiga(B b) {
        auto content = slice(b, 12, be(b, 4) - 4);
        unsigned count = 0;
        uint64_t clock = 0;
        while (!content.empty()) {
            S id;
            auto f = chunk(content, id);
            require(++count <= 65536);
            if (id != "FORM")
                continue;
            require(text(f).starts_with("ILBM"));
            f = f.subspan(4);
            Frame frame;
            unsigned ticks = 0;
            bool body = false;
            while (!f.empty()) {
                auto c = chunk(f, id);
                require(++count <= 65536);
                if (id == "BMHD") {
                    Packet p{c};
                    unsigned x = p.big(2), y = p.big(2);
                    p.big(4);
                    auto n = p.get();
                    require((!w || (x == w && y == h && bits == n)) && n >= 1 && n <= 8);
                    w = x;
                    h = y;
                    bits = n;
                    dimensions(w, h);
                    stride = ((w + 15) / 16) * 2;
                    mask = p.get();
                    compression = p.get();
                    p.get();
                    transparent = p.big(2);
                    require(mask <= 2 && compression <= 1);
                } else if (id == "CAMG")
                    display = be(c, 0);
                else if (id == "ANHD") {
                    require(c.size() >= 24);
                    frame.mode = c[0];
                    ticks = be(c, 14);
                    frame.interleave = c[18];
                    frame.flags = be(c, 20);
                } else if (id == "BODY" || id == "DLTA") {
                    require(frame.data.empty());
                    frame.data = c;
                    body = id == "BODY";
                } else if (id == "CMAP") {
                    require(c.size() <= 768 && c.size() % 3 == 0);
                    frame.cmap = c;
                }
            }
            require(w && frame.interleave <= 2 && !frame.data.empty() && body == (frame.mode == 0) &&
                    (!frames.empty() || body));
            if (!ticks)
                ticks = 6;
            require(ticks <= 216000 && frames.size() < 16384);
            auto ms = [](uint64_t t) { return (t * 1000 + 30) / 60; };
            frame.delay = unsigned(ms(clock + ticks) - ms(clock));
            clock += ticks;
            frames.push_back(frame);
        }
        require(!frames.empty() && (!(display & 2048) || bits == 6 || bits == 8));
    }
    void unpack(V &out, B body) {
        Packet data{body};
        for (unsigned y = 0; y < h; ++y)
            for (unsigned p = 0; p < bits + (mask == 1); p++) {
                auto start = (size_t(p) * h + y) * stride;
                if(!compression){
                    require(data.bytes.size()>=stride);
                    std::copy_n(data.bytes.data(),stride,out.data()+start);
                    data.bytes=data.bytes.subspan(stride);
                    continue;
                }
                for (unsigned x = 0; x < stride;) {
                    int run = int8_t(data.get());
                    if (run == -128)
                        continue;
                    unsigned n = unsigned(std::abs(run)) + 1;
                    require(n <= stride - x);
                    if (run < 0) {
                        std::fill_n(out.data() + start + x, n, uint8_t(data.get()));
                        x += n;
                    } else
                        while (n--)
                            out[start + x++] = uint8_t(data.get());
                }
            }
    }
    void delta(V &out, const Frame &frame) {
        auto b = frame.data;
        bool wide = frame.flags & 1, split = frame.mode == 7;
        require(split || frame.mode == 5 || frame.mode == 8);
        unsigned step = frame.mode == 5 ? 1 : wide ? 4 : 2;
        for (unsigned p = 0; p < bits; p++) {
            unsigned off = be(b, 4 * p);
            if (!off)
                continue;
            require(off < b.size());
            Packet ops{b.subspan(off)}, values{};
            if (split) {
                auto val = be(b, 32 + p * 4);
                require(val <= b.size());
                values.bytes = b.subspan(val);
            }
            auto &data = split ? values : ops;
            for (unsigned x = 0; x < stride; x += step) {
                unsigned unit = std::min(step, stride - x), field = frame.mode == 8 ? unit : 1;
                unsigned sign = 1u << (8 * field - 1), y = 0;
                for (unsigned n = ops.big(field); n; n--) {
                    unsigned code = ops.big(field);
                    if (code && code < sign) {
                        require(code <= h - y);
                        y += code;
                        continue;
                    }
                    unsigned run = code ? code - sign : ops.big(field);
                    require(run <= h - y);
                    unsigned value = code ? 0 : data.big(unit);
                    while (run--) {
                        if (code)
                            value = data.big(unit);
                        auto row = out.data() + (size_t(p) * h + y++) * stride + x;
                        for (unsigned j = 0; j < unit; j++) {
                            auto v = uint8_t(value >> (8 * (unit - 1 - j)));
                            row[j] = frame.flags & 2 ? row[j] ^ v : v;
                        }
                    }
                }
            }
        }
    }
    Image draw(unsigned number) {
        if (index > number + 1)
            index = 0;
        auto size = size_t(stride) * h * (bits + (mask == 1));
        if (!index) {
            for (unsigned i = 0; i < 256; i++)
                colors[i] = {uint8_t(i), uint8_t(i), uint8_t(i), 255};
            planes[0].assign(size, 0);
            planes[1].assign(size, 0);
        }
        try {
            while (index <= number) {
                auto &f = frames.at(index);
                auto &dst = planes[index & 1];
                if (f.mode == 0) {
                    unpack(dst, f.data);
                    planes[(index + 1) & 1] = dst;
                } else {
                    if (f.interleave == 1)
                        dst = planes[(index + 1) & 1];
                    delta(dst, f);
                }
                for (unsigned j = 0; j < f.cmap.size() / 3; j++)
                    colors[j] = {f.cmap[j * 3 + 2], f.cmap[j * 3 + 1], f.cmap[j * 3], 255};
                if ((display & 128) && bits == 6)
                    for (unsigned i = 0; i < 32; i++)
                        for (unsigned c = 0; c < 3; c++)
                            colors[i + 32][c] = colors[i][c] >> 1;
                index++;
            }
        } catch (...) {
            index = 0;
            throw;
        }
        Image out{w, h, V(size_t(w) * h * 4)};
        auto &source = planes[number & 1];
        for (unsigned y = 0; y < h; y++) {
            auto color = colors[0];
            for (unsigned x = 0; x < w; x++) {
                auto offset = y * stride + x / 8;
                unsigned v = 0;
                auto bit = [&](unsigned p) {
                    return (source[offset + size_t(p) * stride * h] >> (7 - x % 8)) & 1u;
                };
                for (unsigned p = 0; p < bits; p++)
                    v |= bit(p) << p;
                if (display & 2048) {
                    unsigned command = v >> (bits - 2), level = v & ((1u << (bits - 2)) - 1);
                    if (!command)
                        color = colors[level];
                    else
                        color[command == 1   ? 0
                              : command == 2 ? 2
                                             : 1] = uint8_t(bits == 6 ? level * 17 : (level << 2) | (level >> 4));
                } else
                    color = colors[v];
                color[3] = ((mask == 1 && !bit(bits)) || (mask == 2 && v == transparent)) ? 0 : 255;
                std::memcpy(out.pixels.data() + 4 * (y * w + x), color.data(), 4);
            }
        }
        return out;
    }
};
template <class Reader> Scene retro(B b, S name) {
    auto r = std::make_shared<Reader>(b);
    Scene scene{{name, r->w, r->h}, unsigned(r->frames.size())};
    scene.draw = [r](unsigned i, unsigned) { return r->draw(i); };
    scene.delay = [r](unsigned i) {
        if constexpr (std::is_same_v<Reader, Flic>)
            return r->times.at(i);
        else
            return r->frames.at(i).delay;
    };
    return scene;
}
