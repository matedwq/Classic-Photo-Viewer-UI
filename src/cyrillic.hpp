#pragma once
#include <string_view>
namespace cpv {
// Apply only when the producer explicitly requests Windows Cyrillic.
// An explicit glyph name or Unicode map in a font still takes precedence.
constexpr unsigned windows_cyrillic(unsigned code){
    constexpr unsigned high[]={
        0x402,0x403,0x201a,0x453,0x201e,0x2026,0x2020,0x2021,
        0x20ac,0x2030,0x409,0x2039,0x40a,0x40c,0x40b,0x40f,
        0x452,0x2018,0x2019,0x201c,0x201d,0x2022,0x2013,0x2014,
        0xfffd,0x2122,0x459,0x203a,0x45a,0x45c,0x45b,0x45f,
        0xa0,0x40e,0x45e,0x408,0xa4,0x490,0xa6,0xa7,
        0x401,0xa9,0x404,0xab,0xac,0xad,0xae,0x407,
        0xb0,0xb1,0x406,0x456,0x491,0xb5,0xb6,0xb7,
        0x451,0x2116,0x454,0xbb,0x458,0x405,0x455,0x457
    };
    if(code<128||code>255)return code;
    return code<192?high[code-128]:0x410+code-192;
}

// A byte is interpreted only under an explicit encoding. A PostScript
// font may carry that encoding as a suffix, e.g. /Helvetica-KOI8-R.
enum class Cyrillic { none, windows, dos, koi8r, koi8u, mac, iso5 };
constexpr Cyrillic cyrillic_encoding(std::string_view name,bool suffix=false){
    if(name.starts_with('/'))name.remove_prefix(1);
    auto matches=[&](std::string_view key){
        if(key.size()>name.size())return false;
        auto start=name.size()-key.size();
        if(start&&(!suffix||(name[start-1]!='-'&&name[start-1]!='_')))return false;
        for(unsigned i=0;i<key.size();++i){
            char c=name[start+i];
            if((c>='a'&&c<='z'?c-32:c)!=key[i])return false;
        }
        return true;
    };
    if(matches("WINCYRILLICENCODING")||matches("CP1251")||matches("CP1251ENCODING")||
       matches("WIN1251")||matches("WIN1251ENCODING")||matches("WINDOWS-1251")||
       matches("WINDOWS1251")||matches("ANSI_1251"))return Cyrillic::windows;
    if(matches("CP866")||matches("CP866ENCODING")||matches("DOS866")||matches("DOS_866"))
        return Cyrillic::dos;
    if(matches("KOI8-R")||matches("KOI8R")||matches("KOI8RENCODING"))return Cyrillic::koi8r;
    if(matches("KOI8-U")||matches("KOI8U")||matches("KOI8UENCODING"))return Cyrillic::koi8u;
    if(matches("ISO-8859-5")||matches("ISO8859-5")||matches("ISO8859-5ENCODING")||
       matches("CP28595"))return Cyrillic::iso5;
    if(matches("MACCYRILLIC")||matches("MACCYRILLICENCODING"))return Cyrillic::mac;
    return Cyrillic::none;
}
constexpr unsigned cyrillic_byte(Cyrillic page,unsigned c){
    if(c<128||c>255)return c;
    if(page==Cyrillic::windows)return windows_cyrillic(c);
    if(page==Cyrillic::iso5){
        if(c<=0xa0||c==0xad)return c;
        return c==0xf0?0x2116:c==0xfd?0xa7:c+0x360;
    }
    if(page==Cyrillic::dos){
        if(c<176)return 0x410+c-128;
        if(c>=224&&c<240)return 0x440+c-224;
        constexpr auto box=U"░▒▓│┤╡╢╖╕╣║╗╝╜╛┐└┴┬├─┼╞╟╚╔╩╦╠═╬╧╨╤╥╙╘╒╓╫╪┘┌█▄▌▐▀";
        constexpr auto end=U"ЁёЄєЇїЎў°∙·√№¤■\u00a0";
        return c<224?box[c-176]:end[c-240];
    }
    if(page==Cyrillic::mac){
        if(c<160)return 0x410+c-128;
        if(c>=224)return c==255?0x20ac:0x430+c-224;
        constexpr auto mid=U"†°Ґ£§•¶І®©™Ђђ≠Ѓѓ∞±≤≥іµґЈЄєЇїЉљЊњ"
                           U"јЅ¬√ƒ≈∆«»…\u00a0ЋћЌќѕ–—“”‘’÷„ЎўЏџ№Ёёя";
        return mid[c-160];
    }
    if(page==Cyrillic::koi8r||page==Cyrillic::koi8u){
        if(c>=192){
            constexpr auto low=U"юабцдефгхийклмнопярстужвьызшэщчъ";
            return low[c&31]-(c>=224?32:0);
        }
        if(page==Cyrillic::koi8u&&c>=160){
            unsigned base=c>=176?32:0;
            switch(c&15){
                case 4:return 0x454-(base?80:0);
                case 6:return 0x456-(base?80:0);
                case 7:return 0x457-(base?80:0);
                case 13:return 0x491-(base?1:0);
            }
        }
        constexpr auto box=U"─│┌┐└┘├┤┬┴┼▀▄█▌▐░▒▓⌠■∙√≈≤≥\u00a0⌡°²·÷"
                           U"═║╒ё╓╔╕╖╗╘╙╚╛╜╝╞╟╠╡Ё╢╣╤╥╦╧╨╩╪╫╬©";
        return box[c-128];
    }
    return c;
}
}
