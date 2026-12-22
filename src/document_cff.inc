// CFF1 fonts in PDF FontFile3 streams. Interpret only bounded Type 2 outlines.
// String IDs and operators follow the CFF and Type 2 specifications.
struct CompactFont {
    Bytes storage;
    B raw;
    std::vector<B> chars, global;
    std::vector<std::vector<B>> locals;
    std::vector<uint8_t> selector;
    std::map<U,U> cidGlyph;
    std::map<Str, U> names;
    std::map<U, Str> paths;
    std::array<U, 256> codes{};
    U glyphs = 0;
    double em = 1000;
    size_t remaining = 300000;
    static U get(B &b, U count = 1) {
        U v = be(b, 0, count);
        b = b.subspan(count);
        return v;
    }
    static std::vector<B> index(B &data) {
        U n = get(data, 2);
        std::vector<B> out;
        if (!n)
            return out;
        U size = get(data);
        check(size >= 1 && size <= 4);
        auto offsets = slice(data, 0, (n + 1) * size);
        data = data.subspan(offsets.size());
        U prev = get(offsets, size);
        check(prev == 1);
        for (U i = 0; i < n; i++) {
            U end = get(offsets, size);
            check(end >= prev && end - 1 <= data.size());
            out.push_back(data.subspan(prev - 1, end - prev));
            prev = end;
        }
        data = data.subspan(prev - 1);
        return out;
    }
    static double operand(B &b, U op) {
        if (op == 28)
            return int16_t(get(b, 2));
        if (op == 29)
            return int32_t(get(b, 4));
        if (op == 255)
            return int32_t(get(b, 4)) / 65536.;
        if (op < 247)
            return int(op) - 139;
        if (op < 251)
            return (op - 247) * 256 + get(b) + 108;
        return -int((op - 251) * 256 + get(b) + 108);
    }
    static std::map<U, std::vector<double>> dictionary(B data) {
        std::map<U, std::vector<double>> fields;
        std::vector<double> values;
        while (!data.empty()) {
            U op = get(data);
            if (op == 30) {
                Str number;
                for (bool done = false; !done;) {
                    auto byte = get(data);
                    for (auto digit : {byte >> 4, byte & 15}) {
                        if (digit == 15) {
                            done = true;
                            break;
                        }
                        check(digit != 13 && number.size() < 48);
                        if (digit == 12)
                            number += "e-";
                        else
                            number += "0123456789.exx-"[digit];
                    }
                }
                double v = 0;
                auto r = std::from_chars(number.data(), number.data() + number.size(), v);
                check(r.ec == std::errc() && std::isfinite(v));
                values.push_back(v);
            } else if (op >= 28)
                values.push_back(operand(data, op));
            else {
                if (op == 12)
                    op = 256 + get(data);
                fields[op] = values;
                values.clear();
            }
            check(values.size() <= 48);
        }
        return fields;
    }
    static size_t offset(double v) {
        check(v >= 0 && v <= 64u * 1024 * 1024 && std::floor(v) == v);
        return size_t(v);
    }
    static Str standard(U id) {
        if ((id >= 34 && id <= 59) || (id >= 66 && id <= 91))
            return Str(1, char(id + 31));
        static constexpr S low[] = {"",        "space",     "exclam",     "quotedbl",  "numbersign", "dollar",
                                    "percent", "ampersand", "quoteright", "parenleft", "parenright", "asterisk",
                                    "plus",    "comma",     "hyphen",     "period",    "slash",      "zero",
                                    "one",     "two",       "three",      "four",      "five",       "six",
                                    "seven",   "eight",     "nine",       "colon",     "semicolon",  "less",
                                    "equal",   "greater",   "question",   "at"};
        static constexpr S mid[] = {"bracketleft", "backslash",  "bracketright",
                                    "asciicircum", "underscore", "quoteleft"};

        if (id < std::size(low))
            return Str(low[id]);
        if (id >= 60 && id <= 65)
            return Str(mid[id - 60]);
        switch (id) {
        case 92:
            return "braceleft";
        case 93:
            return "bar";
        case 94:
            return "braceright";
        case 95:
            return "asciitilde";
        case 104:
            return "quotesingle";
        case 106:
            return "guillemotleft";
        case 111:
            return "endash";
        case 120:
            return "guillemotright";
        case 121:
            return "ellipsis";
        case 125:
            return "acute";
        case 137:
            return "emdash";
        case 161:
            return "degree";
        case 165:
            return "registered";
        case 170:
            return "copyright";
        default:
            return {};
        }
    }
    CompactFont(Bytes bytes, S differences, bool winAnsi, bool cid = false) : storage(std::move(bytes)), raw(storage) {
        check(raw.size() >= 4 && raw[0] == 1 && raw[2] >= 4 && raw[2] <= raw.size());
        auto tail = raw.subspan(raw[2]);
        index(tail);
        auto top = index(tail);
        check(top.size() == 1);
        auto dict = dictionary(top.front());
        auto strings = index(tail);
        global = index(tail);
        auto from = [&](size_t pos) {
            check(pos <= raw.size());
            return raw.subspan(pos);
        };
        check(dict[17].size() == 1 && dict.contains(286) == cid);
        auto seq = from(offset(dict[17][0]));
        chars = index(seq);
        glyphs = U(chars.size());
        check(glyphs > 0);
        if (dict.contains(263)) {
            auto &m = dict[263];
            check(m.size() == 6 && m[0] > 0 && m[0] == m[3] && !m[1] && !m[2] && !m[4] && !m[5]);
            em = 1. / m[0];
            check(em >= 1 && em <= 65536);
        }
        // FDArray private dictionaries supply distinct local subroutines.
        // Bound aggregate work even for overlapping dictionary offsets.
        size_t left = 16u << 20;
        auto addPrivate = [&](auto &fd) {
            auto &local = locals.emplace_back();
            if (fd[18].size() != 2)
                return;
            auto pos = offset(fd[18][1]), size = offset(fd[18][0]);
            charge(left, size);
            auto priv = dictionary(slice(raw, pos, size));
            if (priv[19].size() == 1) {
                auto sub = from(pos + offset(priv[19][0]));
                charge(left, be(sub,0,2) * sizeof(B));
                local = index(sub);
            }
        };
        selector.resize(glyphs);
        if (cid) {
            check(dict[292].size() == 1 && dict[293].size() == 1);
            auto fds = from(offset(dict[292][0]));
            auto entries = index(fds);
            check(!entries.empty() && entries.size() <= 256);
            for (auto entry : entries) {
                auto fd = dictionary(entry);
                addPrivate(fd);
            }
            auto sel = from(offset(dict[293][0]));
            U format = get(sel);
            if (format == 0) {
                for (auto &v : selector)
                    v = uint8_t(get(sel));
            } else {
                check(format == 3);
                U ranges = get(sel, 2), first = get(sel, 2);
                check(ranges && ranges <= glyphs && !first);
                while (ranges--) {
                    U fd = get(sel), end = get(sel, 2);
                    check(first < end && end <= glyphs);
                    std::fill(selector.begin()+first, selector.begin()+end, uint8_t(fd));
                    first = end;
                }
                check(first == glyphs);
            }
            for (auto fd : selector)
                check(fd < locals.size());
        } else
            addPrivate(dict);
        U next = 1;
        auto assign = [&](U sid) {
            check(next < glyphs);
            if (cid) {
                check(sid <= 65535 && cidGlyph.emplace(sid, next).second);
                ++next;
                return;
            }
            Str name;
            if (sid >= 391) {
                check(sid - 391 < strings.size() && strings[sid - 391].size() <= 256);
                name = view(strings[sid - 391]);
            } else
                name = standard(sid);
            if (!name.empty())
                names[name] = next;
            if (sid >= 1 && sid <= 95)
                codes[31 + sid] = next;
            // WinAnsi character codes 192..255 select Adobe's named
            // Latin glyphs even when a subset has no explicit Encoding.
            if (winAnsi) {
                static constexpr U sidForCode[]{
                    174,171,172,176,173,175,138,177,181,178,179,180,185,182,183,184,
                    154,186,190,187,188,191,189,168,141,196,193,194,195,197,157,149,
                    203,200,201,205,202,204,144,206,210,207,208,209,214,211,212,213,
                    167,215,219,216,217,220,218,159,147,225,222,223,224,226,162,227};
                for (U k=0; k<64; ++k)
                    if (sidForCode[k]==sid) codes[k+192]=next;
            }
            ++next;
        };
        size_t start = dict[15].empty() ? 0 : offset(dict[15][0]);
        if (start == 0) {
            while (next < glyphs)
                assign(next);
        } else {
            check(start > 2);
            auto set = from(start);
            U type = get(set);
            check(type <= 2);
            while (next < glyphs) {
                U sid = get(set, 2), count = type ? get(set, type) : 0;
                for (U j = 0; j <= count; j++)
                    assign(sid + j);
            }
        }
        if (cid) return;
        if (!dict[16].empty() && dict[16][0] > 1) {
            auto enc = from(offset(dict[16][0]));
            U type = get(enc) & 127, n = get(enc);
            check(type <= 1);
            U gid = 1;
            for (U i = 0; i < n; i++) {
                U first = get(enc), count = type ? get(enc) : 0;
                check(first + count < 256);
                for (U j = 0; j <= count; j++) {
                    check(gid < glyphs);
                    codes[first + j] = gid++;
                }
            }
        }
        U code = 0;
        while (!differences.empty()) {
            auto item = token(differences);
            if (item.empty())
                break;
            if (!item.starts_with('/'))
                code = integer(item);
            else {
                check(code < 256);
                auto it = names.find(Str(item.substr(1)));
                if (it != names.end())
                    codes[code] = it->second;
                ++code;
            }
        }
    }
    U map(U code) const { return cidGlyph.empty() ? codes.at(code) : cidGlyph.contains(code) ? cidGlyph.at(code) : 0; }
    double advance(U) const { return .55; }
    const Str &shape(U gid) {
        if (auto it = paths.find(gid); it != paths.end())
            return it->second;
        Str path;
        std::vector<double> args;
        double x = 0, y = 0;
        U stems = 0;
        auto point = [&](char op, double a, double b) {
            x += a;
            y += b;
            path += op;
            path += fmt(x) + " " + fmt(y);
            check(path.size() <= 128u * 1024);
        };
        auto curve = [&](double a, double b, double c, double d, double e, double f) {
            point('C', a, b);
            point(' ', c, d);
            point(' ', e, f);
        };
        auto run = [&](auto &&self, B data, U depth) -> bool {
            check(depth < 12);
            while (!data.empty()) {
                charge(remaining, 1);
                auto op = get(data);
                if (op == 28 || op >= 32) {
                    check(args.size() < 48);
                    args.push_back(operand(data, op));
                    continue;
                }
                size_t i = 0, n = args.size();
                auto pop = [&]() {
                    check(i < n);
                    return args[i++];
                };
                if (op == 10 || op == 29) {
                    check(n);
                    auto &table = op == 10 ? locals.at(selector.at(gid)) : global;
                    auto id = args.back() + (table.size() < 1240 ? 107 : table.size() < 33900 ? 1131 : 32768);
                    args.pop_back();
                    check(offset(id) < table.size());
                    if (self(self, table[size_t(id)], depth + 1))
                        return true;
                    continue;
                }
                if (op == 11)
                    return false;
                if (op == 14) {
                    if (!path.empty())
                        path += "Z";
                    return true;
                }
                if (op == 1 || op == 3 || op == 18 || op == 23 || op == 19 || op == 20) {
                    stems += U(n / 2);
                    check(stems <= 96);
                    if (op == 19 || op == 20) {
                        U bytes = (stems + 7) / 8;
                        check(data.size() >= bytes);
                        data = data.subspan(bytes);
                    }
                } else if (op == 4 || op == 21 || op == 22) {
                    if (!path.empty())
                        path += "Z";
                    U needed = op == 21 ? 2 : 1;
                    check(n == needed || n == needed + 1);
                    point('M', op == 4 ? 0 : args[n - needed], op == 22 ? 0 : args.back());
                } else if (op == 6 || op == 7) {
                    for (bool horizontal = op == 6; i < n; horizontal = !horizontal)
                        point('L', horizontal ? pop() : 0, horizontal ? 0 : pop());
                } else if (op == 5 || op == 8 || op == 24 || op == 25) {
                    while (i < n) {
                        if (op == 5 || (op == 24 && n - i == 2) || (op == 25 && n - i > 6)) {
                            check(n - i >= 2);
                            point('L', args[i], args[i + 1]);
                            i += 2;
                        } else {
                            check(n - i >= 6);
                            curve(args[i], args[i + 1], args[i + 2], args[i + 3], args[i + 4], args[i + 5]);
                            i += 6;
                        }
                    }
                } else if (op == 26 || op == 27 || op == 30 || op == 31) {
                    bool horizontal = op == 27 || op == 31, alternate = op >= 30;
                    double initial = (!alternate && (n & 1)) ? pop() : 0;
                    while (i < n) {
                        double a = pop(), b = pop(), c = pop(), d = pop();
                        double last = alternate && n - i == 1 ? pop() : 0;
                        curve(horizontal ? a : initial, horizontal ? initial : a, b, c,
                              (horizontal != alternate) ? d : last, (horizontal != alternate) ? last : d);
                        initial = 0;
                        if (alternate)
                            horizontal = !horizontal;
                    }
                } else
                    check(false);
                args.clear();
            }
            return false;
        };
        check(gid < glyphs && run(run, chars[gid], 0));
        return paths.emplace(gid, std::move(path)).first->second;
    }
};
