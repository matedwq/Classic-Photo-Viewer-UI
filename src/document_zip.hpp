#pragma once
#include "deflate.hpp"
#include "layers.hpp"
#include <map>
#include <string>
namespace cpv::layers {
// Use the same directory parser for a memory view and a seekable shell input.
// Only selected entries are read. Entry names are never file-system paths.
struct Archive {
    TiffInput input;
    struct Item {
        unsigned flags, method, crc, size, packed, offset;
    };
    std::map<std::string, Item, std::less<>> entries;
    Size start{}, left = 128ull << 20;
    Bytes read(Size offset, Size n) const {
        require(offset <= input.length && n <= input.length - offset);
        Bytes out(n);
        if (input.read)
            input.read(input.context, offset, out);
        else
            std::copy_n(input.memory.data() + offset, n, out.data());
        return out;
    }
    explicit Archive(TiffInput source) : input(source) {
        require(input.length >= 22);
        auto tail = read(input.length - 22, 22);
        if (le(tail, 0) != 0x06054b50 || le(tail, 20, 2)) {
            auto n = std::min<Size>(input.length, 65557);
            tail = read(input.length - n, n);
        }
        auto end = text(tail).rfind("PK\5\6");
        require(end != Str::npos && end + 22 + le(tail, end + 20, 2) == tail.size());
        unsigned count = le(tail, end + 10, 2), n = le(tail, end + 12);
        start = le(tail, end + 16);
        auto directoryEnd = input.length - tail.size() + end;
        // Small packages written with mandatory ZIP64 end records.
        if (count == 65535) {
            require(directoryEnd >= 76);
            auto ext = read(directoryEnd - 76, 76);
            require(le(ext, 0) == 0x06064b50 && le(ext, 4) == 44 && !le(ext, 8) && !le(ext, 16) && !le(ext, 20) &&
                    le(ext, 56) == 0x07064b50 && !le(ext, 60) && le(ext, 64) == directoryEnd - 76 && !le(ext, 68) &&
                    le(ext, 72) == 1);
            count = le(ext, 32);
            n = le(ext, 40);
            start = le(ext, 48);
            require(le(ext, 24) == count && !le(ext, 28) && !le(ext, 36) && !le(ext, 44) && !le(ext, 52));
            directoryEnd -= 76;
        } else
            require(!le(tail, end + 4) && count == le(tail, end + 8, 2));
        require(count && count <= 8192 && n <= 4 * 1024 * 1024 && start + n == directoryEnd);
        auto directory = read(start, n);
        Reader reader{directory};
        while (count--) {
            auto rec = reader.take(46);
            require(le(rec, 0) == 0x02014b50);
            auto len = le(rec, 28, 2);
            require(len && len <= 4096);
            auto name = text(reader.take(len));
            Item item{le(rec, 8, 2), le(rec, 10, 2), le(rec, 16), le(rec, 24), le(rec, 20), le(rec, 42)};
            require(entries.emplace(name, item).second);
            auto fields = reader.take(le(rec, 30, 2));
            reader.take(le(rec, 32, 2));
            if (item.size == UINT32_MAX || item.packed == UINT32_MAX || item.offset == UINT32_MAX) {
                Reader extra{fields};
                while (!extra.data.empty()) {
                    auto tag = extra.take(4);
                    Reader data{extra.take(le(tag, 2, 2))};
                    if (le(tag, 0, 2) != 1)
                        continue;
                    auto &entry = entries.at(std::string(name));
                    for (auto field : {&entry.size, &entry.packed, &entry.offset})
                        if (*field == UINT32_MAX) {
                            auto num = data.take(8);
                            require(!le(num, 4));
                            *field = le(num, 0);
                        }
                    break;
                }
            }
        }
        require(reader.data.empty());
    }
    Size payload(Str name, const Item& e) const {
        auto local = read(e.offset, 30);
        require(le(local, 0) == 0x04034b50 && le(local, 8, 2) == e.method && le(local, 26, 2) == name.size());
        require(text(read(Size(e.offset) + 30, name.size())) == name);
        auto p = Size(e.offset) + 30 + name.size() + le(local, 28, 2);
        require(p + e.packed <= start);
        return p;
    }
    Bytes get(Str name, Size limit) {
        auto it = entries.find(name);
        require(it != entries.end());
        auto e = it->second;
        require(!(e.flags & 1) && (!e.method || e.method == 8) && e.size && e.size <= limit && e.size <= left &&
                e.packed <= limit + 65536);
        left -= e.size;
        auto p = payload(name, e);
        auto data = read(p, e.packed);
        if (e.method)
            data = deflate::inflate_raw(data, e.size);
        require(data.size() == e.size && scene::crc(data) == e.crc);
        return data;
    }
    Str format() {
        if(entries.contains("document.json")&&entries.contains("meta.json")){
            auto p=entries.lower_bound("pages/");
            if(entries.contains("previews/preview.png")||
               (p!=entries.end()&&p->first.starts_with("pages/")))return "Sketch";
        }
        if(entries.contains("metadata.info")&&entries.at("metadata.info").size>=16){
            const auto& catalog=entries.at("metadata.info");
            if(!catalog.method&&catalog.packed==catalog.size&&catalog.size>=512&&
               match(read(payload("metadata.info",catalog),16),Str("SQLite format 3\0",16)))return "PXD";
            for(auto ext:{".heic",".webp",".tiff"})
                if(entries.contains(std::string("QuickLook/Thumbnail")+ext)&&
                   entries.contains(std::string("QuickLook/Icon")+ext))return "PXD";
        }
        if(entries.contains("document/info")&&match(read(0,8),"PXMDMETA"))return "PXM";
        if(entries.contains("Document.archive") &&
           (entries.contains("QuickLook/Thumbnail.png") ||
            std::any_of(entries.begin(),entries.end(),[](const auto& entry){
                auto& name=entry.first;
                return name.ends_with(".lz4")||name.ends_with(".chunk");
            })))
            return "Procreate";
        if (entries.contains("mimetype") && entries.at("mimetype").size) {
            auto mime = get("mimetype", 128);
            if (text(mime) == "application/x-vnd.corel.draw.document+zip" ||
                text(mime) == "application/x-vnd.corel.zcf.draw.document+zip")
                return "CDR";
            if (text(mime) == "image/openraster")
                return "ORA";
            if (text(mime) == "application/x-krita")
                return "KRA";
        }
        if (entries.contains("maindoc.xml"))
            return "KRA";
        if (entries.contains("stack.xml"))
            return "ORA";
        return {};
    }
};
} // namespace cpv::layers
