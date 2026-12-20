// RAR 4 and 5 entry directories. Work only on independent file records.
namespace rarfile {
struct Cursor {
    B b;
    size_t p = 0;
    B take(size_t n) {
        auto v = slice(b, p, n);
        p += n;
        return v;
    }
    U read(U n) { return le(take(n), 0, n); }
    U var() {
        uint64_t v = 0;
        for (U i = 0; i < 5; i++) {
            U d = read(1);
            v |= uint64_t(d & 127) << (7 * i);
            if (d < 128) {
                check(v <= UINT32_MAX);
                return U(v);
            }
        }
        throw std::runtime_error("Invalid RAR integer");
    }
};
struct Item {
    Str name;
    size_t offset, packed;
    U size, sum, method;
    bool hasSum, solid;
};
#include "document_rar.inc"
} // namespace rarfile
static Bytes readAt(TiffInput input, size_t start, size_t count) {
    check(start <= input.length && count <= input.length - start);
    if (!input.read) {
        auto part = slice(input.memory, start, count);
        return Bytes(part.begin(), part.end());
    }
    Bytes part(count);
    if (count)
        input.read(input.context, start, part);
    return part;
}
Scene rar(TiffInput input) {
    using namespace rarfile;
    auto signature = readAt(input, 0, 8);
    check(view(signature).starts_with("Rar!\032\007"));
    bool modern = signature[6] == 1;
    check(modern ? signature[7] == 0 : signature[6] == 0);
    size_t position = modern ? 8 : 7, metadata = 4u << 20;
    std::vector<Item> entries;
    for (U i = 0; position < input.length; ++i) {
        check(i < 8192);
        U n = 0;
        Item a{};
        auto prefix = readAt(input, position, std::min<size_t>(9, input.length - position));
        Cursor pre{prefix};
        pre.read(4);
        U header = modern ? pre.var() : le(prefix, 5, 2);
        check(header <= 65536);
        if (modern)
            header += U(pre.p);
        charge(metadata, header);
        auto head = readAt(input, position, header);
        B b = head;
        Cursor r{b};
        if (modern) {
            U crcHead = r.read(4);
            auto start = r.p;
            auto len = r.var();
            check(len <= 65536);
            Cursor h{r.take(len)};
            check(crc(b.subspan(start, r.p - start)) == crcHead);
            U type = h.var(), flags = h.var();
            check(!(flags & 24) && type != 4);
            if (flags & 1)
                check(h.var() <= len);
            if (flags & 2)
                n = h.var();
            if (type == 5)
                break;
            if (type == 2) {
                U opts = h.var();
                check(!(opts & 8));
                a.size = h.var();
                h.var();
                if (opts & 2)
                    h.read(4);
                a.hasSum = (opts & 4) != 0;
                if (a.hasSum)
                    a.sum = h.read(4);
                U compression = h.var();
                a.solid = (compression & 64) != 0;
                check((compression & 63) == 0);
                a.method = (compression >> 7) & 7;
                h.var();
                auto size = h.var();
                check(size <= 4096);
                a.name = view(h.take(size));
                if (opts & 1)
                    a.name = {};
            }
        } else {
            U crcHead = r.read(2);
            auto start = r.p;
            U code = r.read(1), flags = r.read(2), len = r.read(2);
            check(len >= 7);
            Cursor h{r.take(len - 7)};
            check((crc(b.subspan(start, len - 2)) & 65535) == crcHead);
            if (flags & 32768)
                n = h.read(4);
            if (code == 123)
                break;
            if (code == 116) {
                check(!(flags & 0x117));
                a.size = h.read(4);
                h.read(1);
                a.sum = h.read(4);
                a.hasSum = true;
                h.read(5);
                a.method = h.read(1) - 48;
                U size = h.read(2);
                h.read(4);
                check(size <= 4096);
                a.name = view(h.take(size));
            }
        }
        position += header;
        check(n <= input.length - position);
        a.offset = position;
        a.packed = n;
        position += n;
        if (a.size)
            entries.push_back(a);
    }
    std::vector<U> pages;
    for (U i = 0; i < entries.size(); ++i)
        if (imageName(entries[i].name))
            pages.push_back(i);
    std::stable_sort(pages.begin(), pages.end(), [&](U x, U y) { return natural(entries[x].name, entries[y].name); });
    U count = U(pages.size());
    return comic("CBR", count, [input, modern, list = std::move(entries), pages = std::move(pages)](U i) {
        auto end = pages.at(i), start = end;
        while (start && list[start].solid)
            --start;
        check(!list[start].solid && end - start < 256);
        Window window;
        size_t offset = 0;
        for (U j = start; j <= end; j++) {
            const auto &a = list[j];
            offset = window.out.size();
            check(a.size <= 32u << 20 && a.method <= 5 && a.packed <= 33u << 20 && offset + a.size <= 64u << 20);
            auto packed = readAt(input, a.offset, a.packed);
            if (!a.method) {
                check(packed.size() == a.size);
                window.out.insert(window.out.end(), packed.begin(), packed.end());
            } else
                window.expand(packed, U(offset) + a.size, modern);
            check(!a.hasSum || crc(B(window.out).subspan(offset)) == a.sum);
        }
        if (!offset)
            return std::move(window.out);
        return Bytes(window.out.begin() + offset, window.out.end());
    });
}
