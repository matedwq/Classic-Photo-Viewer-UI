// Macintosh QuickDraw pictures. Render simple vector records with the native path engine. Never
// invoke QuickTime, a font service or external picture handlers.
bool picture(B b) {
    return b.size() >= 14 && be(b, 2, 2) != be(b, 6, 2) && be(b, 4, 2) != be(b, 8, 2) &&
           (be(b, 10) == 0x001102ff || (be(b, 10, 2) == 0x1101 && (!be(b, 0, 2) || be(b, 0, 2) == (b.size() & 65535))));
}
void pict(B b, Output &o) {
    bool wide = !b[10];
    Cursor r{b, wide ? 14u : 12u};
    auto region = [&]() {
        U n = r.word();
        check(n >= 2);
        r.take(n - 2);
    };
    auto num=[](int n){return std::to_string(n);};
    auto coord=[&](){return int(int16_t(r.word()));};
    int top=int16_t(be(b,2,2)),left=int16_t(be(b,4,2));
    int w=int16_t(be(b,8,2))-left,h=int16_t(be(b,6,2))-top;
    int px=0,py=0,tx=0,ty=0,pen=1,font=12;
    std::string ink="#000000",paper="#ffffff",shapes,polygon;
    int arc[4]{};
    std::array<std::string,3> bounds;
    auto style=[&](U mode){
        if(!mode)return " fill='none' stroke='"+ink+"' stroke-width='"+num(pen)+"'/>";
        return " fill='"+(mode==2?paper:ink)+"'/>";
    };
    auto point=[&](){return num(px)+","+num(py);};
    for (U ops = 0; ops < 65536 && r.left(); ++ops) {
        if (wide && (r.pos & 1))
            r.take(1);
        U code = r.word(wide ? 2 : 1);
        if (code==0xff) {
            if (shapes.empty() || w<=0 || h<=0) break;
            if (!o.init("PICT",U(w),U(h))) return;
            auto markup="<svg width='"+num(w)+"' height='"+num(h)+"' viewBox='"+num(left)+" "+num(top)+" "+
                num(w)+" "+num(h)+"'><rect x='"+num(left)+"' y='"+num(top)+"' width='"+num(w)+
                "' height='"+num(h)+"' fill='white'/>"+shapes+"</svg>";
            read_svg(B(reinterpret_cast<const byte*>(markup.data()),markup.size()),&o.im,o.edge);
            return;
        }
        check(shapes.size()<=4u<<20);
        if (code>=0xa2 && code<=0xaf) {r.take(r.word());continue;}
        if (code>=0xb0 && code<=0xcf) continue;
        if (code>=0xd0 && code<=0xfe) {r.take(r.word(4));continue;}
        if ((code>=0x24 && code<=0x27) || code==0x2f ||
            (code>=0x92 && code<=0x97) || (code>=0x9c && code<=0x9f)) {
            r.take(r.word());
            continue;
        }
        if (code>=0x35 && code<0x80 && (code&7)>4) {
            if (!(code&8)) {if (code>=0x70) region(); else r.take(8);}
            if (code>=0x60 && code<0x70) r.take(4);
            continue;
        }
        if (code>=0x88 && code<=0x8f) continue;
        if (code>=0x12 && code<=0x14) {
            U type=r.word();
            r.take(8);
            if (type==0) continue;
            if (type==1) {
                // Indexed PixPat. A solid ink is used for the vector preview.
                U pitch=r.word()&16383;
                auto map=r.take(44);
                int lines=int16_t(be(map,4,2))-int16_t(be(map,0,2));
                check(lines>0 && lines<=8192 && pitch);
                r.take(6);
                r.take(8*(1+r.word()));
                for (int i=0;i<lines;i++)
                    r.take(pitch<8 || be(map,10,2)==1 ? pitch : r.word(pitch>250?2:1));
                continue;
            }
            check(type==2);
        }
        if (code==0x1a || code==0x1b || (code>=0x12 && code<=0x14)) {
            auto &c=code==0x1b || code==0x12 ? paper : ink;
            constexpr char digits[]="0123456789abcdef";
            for (U k=0;k<3;++k) {
                U v=r.word()>>8;
                c[k*2+1]=digits[v>>4];c[k*2+2]=digits[v&15];
            }
            continue;
        }
        if(code==7) {
            r.word();pen=std::clamp(coord(),0,512);
            continue;
        }
        if(code==13) {font=std::clamp(coord(),1,1024);continue;}
        if(code>=0x20 && code<=0x23) {
            if(!(code&1)){py=coord();px=coord();}
            auto start=point();
            if(code&2){px+=int8_t(r.word(1));py+=int8_t(r.word(1));}
            else {py=coord();px=coord();}
            if(pen)shapes+="<path d='M"+start+"L"+point()+"'"+style(0);
            continue;
        }
        if(code>=0x28 && code<=0x2b) {
            if(code==0x28){ty=coord();tx=coord();}
            if(code&1)tx+=int8_t(r.word(1));
            if(code&2)ty+=int8_t(r.word(1));
            auto s=r.take(r.word(1));
            std::string label;
            for(auto c:s) {
                if(c=='&')label+="&amp;";
                else if(c=='<')label+="&lt;";
                else if(c=='>')label+="&gt;";
                else if(c>=32 && c<127)label+=char(c);
            }
            if(!label.empty())shapes+="<text x='"+num(tx)+"' y='"+num(ty)+"' font-size='"+num(font)+
                "' fill='"+ink+"'>"+label+"</text>";
            continue;
        }
        if(code>=0x30 && code<0x60) {
            auto &item=bounds[(code>>4)-3];
            if(!(code&8)) {
                int y=coord(),x=coord(),dy=coord()-y,dx=coord()-x;
                item.clear();
                if(dx>0 && dy>0) {
                    if(code>=0x50)
                        item="<ellipse cx='"+num(x+dx/2)+"' cy='"+num(y+dy/2)+"' rx='"+num(dx/2)+"' ry='"+num(dy/2)+"'";
                    else
                        item="<rect x='"+num(x)+"' y='"+num(y)+"' width='"+num(dx)+"' height='"+num(dy)+"'";
                }
            }
            if(!item.empty() && (code&7)<=4)shapes+=item+style(code&7);
            continue;
        }
        if(code>=0x70 && code<0x80) {
            if(!(code&8)) {
                U n=r.word();
                check(n>=10 && !((n-10)&3));
                r.take(8);
                polygon.clear();
                for(U i=10;i<n;i+=4) {
                    int y=coord(),x=coord();
                    polygon+=num(x)+","+num(y)+" ";
                }
            }
            if(!polygon.empty())shapes+="<polygon points='"+polygon+"'"+style(code&7);
            continue;
        }
        if(code==0x2c || code==0x2e) {r.take(r.word());continue;}
        if(code>=0x60 && code<0x70) {
            if (!(code&8)) {
                for (int &value:arc) value=coord();
            }
            int a=coord(), delta=coord(), rx=(arc[3]-arc[1])/2, ry=(arc[2]-arc[0])/2;
            if (rx<=0 || ry<=0 || !delta) continue;
            int cx=arc[1]+rx, cy=arc[0]+ry;
            auto polar=[&](int angle){
                double t=angle*0.017453292519943295;
                return num(cx+int(std::lround(rx*std::sin(t))))+" "+num(cy-int(std::lround(ry*std::cos(t))));
            };
            if (std::abs(delta)>=360)
                shapes+="<ellipse cx='"+num(cx)+"' cy='"+num(cy)+"' rx='"+num(rx)+"' ry='"+num(ry)+"'"+style(code&7);
            else
                shapes+="<path d='M"+polar(a)+"A"+num(rx)+" "+num(ry)+" 0 "+num(std::abs(delta)>180)+" "+
                    num(delta>0)+" "+polar(a+delta)+((code&7)?"L"+num(cx)+" "+num(cy)+"Z":"")+"'"+style(code&7);
            continue;
        }
        if (code == 0x8200) {
            auto qt = r.take(r.word(4));
            // ImageDescription follows a variable-length matte and mask.
            for (size_t i = 0; i + 86 <= qt.size() && i < 65536; ++i) {
                if (!is(qt.subspan(i + 4), "jpeg"))
                    continue;
                U n = be(qt, i), w = be(qt, i + 32, 2), h = be(qt, i + 34, 2), len = be(qt, i + 44);
                if (n < 86 || n > qt.size() - i || !w || !h || len > qt.size() - i - n)
                    continue;
                auto jpeg = qt.subspan(i + n, len);
                if (jpeg.size() < 4 || be(jpeg, 0, 2) != 0xffd8)
                    continue;
                if (o.init("PICT", w, h)) {
                    o.im = decode_jpeg(jpeg);
                    check(o.im.width == w && o.im.height == h);
                }
                return;
            }
            continue;
        }
        if (code == 0x90 || code == 0x91 || (code >= 0x98 && code <= 0x9b)) {
            bool direct = code >= 0x9a;
            if (direct)
                r.take(4);
            U raw = r.word(), pitch = raw & 0x3fff;
            auto rect = r.take(8);
            auto side = [&](U a) { return int(int16_t(be(rect, a + 4, 2))) - int(int16_t(be(rect, a, 2))); };
            check(side(0) > 0 && side(2) > 0);
            U w = U(side(2)), h = U(side(0)), bits = 1, pack = 0, channels = 1;
            std::array<P, 256> pal{};
            pal[0] = {255, 255, 255, 255};
            pal[1] = {0, 0, 0, 255};
            if (raw & 0x8000) {
                auto map = r.take(36);
                pack = be(map, 2, 2);
                bits = be(map, 18, 2);
                channels = be(map, 20, 2);
                if (!direct) {
                    r.take(4);
                    U flags = r.word(), count = r.word() + 1;
                    check(count <= 256);
                    for (U i = 0; i < count; i++) {
                        U k = r.word();
                        if (flags & 0x8000)
                            k = i;
                        check(k < 256);
                        byte red = byte(r.word() >> 8), green = byte(r.word() >> 8), blue = byte(r.word() >> 8);
                        pal[k] = {blue, green, red, 255};
                    }
                }
            }
            r.take(18);
            if (code & 1)
                region();
            check(bits == 1 || bits == 2 || bits == 4 || bits == 8 || bits == 16 || bits == 32);
            check(pitch >= (w * bits + 7) / 8 && pack <= 4 && (bits != 32 || channels == 3 || channels == 4));
            if (!o.init("PICT", w, h))
                return;
            bool packed = code >= 0x98 && pitch >= 8 && pack != 1 && pack != 2;
            bool planar = packed && bits == 32;
            U bytes = planar ? w * channels : pack == 2 ? w * 3 : pitch;
            check(pack != 2 || bits == 32);
            check(uint64_t(bytes) * h <= 256u * 1024 * 1024);
            std::vector<byte> row(bytes);
            o.allocate();
            for (U y = 0; y < h; y++) {
                if (packed) {
                    U len = r.word(pitch > 250 ? 2 : 1);
                    Cursor line{r.take(len)};
                    unpack(line, row, bits == 16 ? 2 : 1);
                } else
                    std::memcpy(row.data(), r.take(bytes).data(), bytes);
                for (U x = 0; x < w; x++) {
                    P p;
                    if (bits <= 8) {
                        U k = (row[(x * bits) / 8] >> (8 - bits - ((x * bits) & 7))) & ((1u << bits) - 1);
                        p = pal[k];
                        check(p[3]);
                    } else if (bits == 16) {
                        U v = U(row[2 * x]) * 256 + row[2 * x + 1];
                        p = {scale(v & 31, 31), scale((v >> 5) & 31, 31), scale((v >> 10) & 31, 31), 255};
                    } else if (planar) {
                        auto i = (channels - 3) * w + x;
                        p = {row[i + 2 * w], row[i + w], row[i], channels == 4 ? row[x] : byte(255)};
                    } else {
                        U i = (pack == 2 ? 3 : 4) * (x + 1);
                        p = {row[i - 1], row[i - 2], row[i - 3], 255};
                    }
                    o.put(size_t(y) * w + x, p);
                }
            }
            return;
        }
        if (code == 1 || (code >= 0x80 && code <= 0x87))
            region();
        else if (code == 0xa1) {
            r.take(2);
            r.take(r.word());
        } else if (code == 0x0c00)
            r.take(24);
        else if (code >= 0x100 && code < 0x8000)
            r.take((code >> 8) * 2);
        else if (code >= 0x8100)
            r.take(r.word(4));
        else if (code >= 0x8000 || code == 0 || code == 0x1c || code == 0x1e)
            continue;
        else if (code == 2 || code == 9 || code == 10 || code == 16 || code == 32)
            r.take(8);
        else if (code == 3 || code == 5 || code == 8 || code == 13 || code == 0x15 || code == 0x16 || code == 0xa0)
            r.take(2);
        else if (code == 4)
            r.take(1);
        else if ((code >= 6 && code <= 15) || code == 0x21)
            r.take(4);
        else if (code == 0x1a || code == 0x1b || code == 0x1d || code == 0x1f || code == 0x22)
            r.take(6);
        else
            break;
    }
    throw std::runtime_error("Unsupported QuickDraw picture");
}
