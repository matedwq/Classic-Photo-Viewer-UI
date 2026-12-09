#include "jpeg.hpp"
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>
#include <array>
#include <algorithm>
using Bytes=std::vector<std::uint8_t>;
Bytes decode64(std::string_view s){
    constexpr std::string_view alphabet="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    Bytes out;unsigned v=0,n=0;
    for(char c:s){if(c=='=')break;auto pos=alphabet.find(c);if(pos==alphabet.npos)throw std::runtime_error("fixture base64");v=(v<<6)|static_cast<unsigned>(pos);n+=6;if(n>=8){n-=8;out.push_back(static_cast<std::uint8_t>(v>>n));}}
    return out;
}
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void reject(const Bytes& b){try{(void)cpv::decode_jpeg(b);}catch(const std::runtime_error&){return;}throw std::runtime_error("invalid progressive JPEG accepted");}
struct Pair{unsigned w,h;std::string_view baseline,progressive;};
// Independently encoded by Pillow/libjpeg: seeded noise, quality 78,
// optimized Huffman, L 9x9, RGB 17x9 4:2:0, RGB 9x9 4:4:4.
// Both encodings use the same source pixels and quantization.
constexpr Pair pairs[]={
{9,9,
"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAcFBQYFBAcGBgYIBwcICxILCwoKCxYPEA0SGhYbGhkWGRgcICgiHB4mHhgZIzAkJiorLS4tGyIyNTEsNSgsLSz/wAALCAAJAAkBAREA/8QAFgABAQEAAAAAAAAAAAAAAAAABQQI/8QAJRAAAgEDAAsBAAAAAAAAAAAAAQIDAAQFBhESExQhNVV0k7PS/9oACAEBAAA/AIVxMePeBY7iyyMiXIWNZpeNKoFigEawkKFGtkUuVQqE5bRKqG95ie0r7br8UpoT1aTzb75W9Znr/9k=",
"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAcFBQYFBAcGBgYIBwcICxILCwoKCxYPEA0SGhYbGhkWGRgcICgiHB4mHhgZIzAkJiorLS4tGyIyNTEsNSgsLSz/wgALCAAJAAkBAREA/8QAFgABAQEAAAAAAAAAAAAAAAAABAMH/9oACAEBAAAAAYNVmf8A/8QAGhAAAgIDAAAAAAAAAAAAAAAAAAMBBBETM//aAAgBAQABBQLVCzKil1P/xAAgEAABAwIHAAAAAAAAAAAAAAABAAIRAxIQITNRcqGx/9oACAEBAAY/AhDmVDdlJv2EQtLtyPN/jcP/xAAcEAACAQUBAAAAAAAAAAAAAAABESEAEDFBYfD/2gAIAQEAAT8hBggCBECSisgNBLcCuPzy+T//2gAIAQEAAAAQf//EABcQAQEBAQAAAAAAAAAAAAAAAAERECH/2gAIAQEAAT8QAxuhiNABVNRzSGhRX//Z"},
{17,9,
"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAcFBQYFBAcGBgYIBwcICxILCwoKCxYPEA0SGhYbGhkWGRgcICgiHB4mHhgZIzAkJiorLS4tGyIyNTEsNSgsLSz/2wBDAQcICAsJCxULCxUsHRkdLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCz/wAARCAAJABEDASIAAhEBAxEB/8QAGQAAAgMBAAAAAAAAAAAAAAAAAAUBAgMG/8QAKBAAAQMEAAILAAAAAAAAAAAAAQIDBAAFERIUIRUyNDVXdHWUs7TR/8QAFwEAAwEAAAAAAAAAAAAAAAAAAQMFBv/EACcRAAEDAQUJAQAAAAAAAAAAAAECAyERAAQSMVETFVJxgZGS0dLw/9oADAMBAAIRAxEAPwCxRbXb9xTS0KiNZElyOSC2lKgVFfLKiAndJyo9Q4VjNbToq4ynrxJdjqbbQkl6OrCWEncag7E7HKQOQGckrBJ1fSO6YfqMP7opNY+xXXzE/wCZ2jsyhkPAxiKaUmKyD+mdarvC1MXotJyQFdcI5wTIrlORms9AS/ES2+xb/KK5CirE6J8G/m2X3q7wI7H3b//Z",
"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAcFBQYFBAcGBgYIBwcICxILCwoKCxYPEA0SGhYbGhkWGRgcICgiHB4mHhgZIzAkJiorLS4tGyIyNTEsNSgsLSz/2wBDAQcICAsJCxULCxUsHRkdLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCz/wgARCAAJABEDASIAAhEBAxEB/8QAGAAAAwEBAAAAAAAAAAAAAAAAAAEEAgX/xAAXAQADAQAAAAAAAAAAAAAAAAAAAgQF/9oADAMBAAIQAxAAAAF7viFZxyzL/8QAHBAAAgEFAQAAAAAAAAAAAAAAAAIDARITIzIz/9oACAEBAAEFAtdZ3W0wMN5QcH//xAAdEQABAwUBAAAAAAAAAAAAAAABAAIDERIUQVGh/9oACAEDAQE/AZCWS2jVfFlO4F//xAAaEQABBQEAAAAAAAAAAAAAAAAAAhESYZHR/9oACAECAQE/AYsidsZieH//xAAiEAABAgMJAAAAAAAAAAAAAAABAAIDMkEQERI1cnOSsbL/2gAIAQEABj8CxCUTFtEYzi24VbRZjD4BM3Ge1F1P7Nn/xAAdEAACAgEFAAAAAAAAAAAAAAABMREhUQAgQXHR/9oACAEBAAE/IYmwPUANzlSHw9HIwALqG6bXuNmyAb//2gAMAwEAAgADAAAAEBjv/8QAHBEAAgICAwAAAAAAAAAAAAAAASERMQBxgdHx/9oACAEDAQE/ECqoeUNoliadFz557z//xAAZEQADAQEBAAAAAAAAAAAAAAABESFRAPD/2gAIAQIBAT8QYQGMisdB9brucn//xAAcEAEBAAICAwAAAAAAAAAAAAABEQAhEPAxUcH/2gAIAQEAAT8Qd07GIgK1qCqrzkXExhMCphpqg0FqlXHcPmdF68tf/9k="},
{9,9,
"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAcFBQYFBAcGBgYIBwcICxILCwoKCxYPEA0SGhYbGhkWGRgcICgiHB4mHhgZIzAkJiorLS4tGyIyNTEsNSgsLSz/2wBDAQcICAsJCxULCxUsHRkdLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCz/wAARCAAJAAkDAREAAhEBAxEB/8QAFgABAQEAAAAAAAAAAAAAAAAABQEG/8QAJBAAAQMEAAYDAAAAAAAAAAAAAQIDBAAFERIWISM1VHOTsdL/xAAZAQACAwEAAAAAAAAAAAAAAAAFBgECBAf/xAAsEQEAAQIDAg8BAAAAAAAAAAABAgMRAAQhBRITFRYiMzVRUlRyc5GSs9G0/9oADAMBAAIRAxEAPwCxYzbV9cmSGtVOFCXEsJB6Z57lJyQQ4hsFQ21zk4JSatlsrCrlJBE34NwWxa991vpqM7XXsFsjLw1GBGjEuOtxTS0QiGpC42sioc0DdDeNbd4Mv4pX6rTxRtLx8fjD8wV5PZTuS9qv5hy1dls3uH0xQ6r1hV9SP2VMKG1+nqeWv/PjW0446Bj/2Q==",
"/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAcFBQYFBAcGBgYIBwcICxILCwoKCxYPEA0SGhYbGhkWGRgcICgiHB4mHhgZIzAkJiorLS4tGyIyNTEsNSgsLSz/2wBDAQcICAsJCxULCxUsHRkdLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCwsLCz/wgARCAAJAAkDAREAAhEBAxEB/8QAFgABAQEAAAAAAAAAAAAAAAAABAAF/8QAGQEAAgMBAAAAAAAAAAAAAAAABAUAAQMG/9oADAMBAAIQAxAAAAGuG0LcOn13HQf/xAAZEAACAwEAAAAAAAAAAAAAAAAAAwECFDP/2gAIAQEAAQUCrWIftWK4n//EACYRAAADAw0AAAAAAAAAAAAAAAABAgMR8AQQFSEiMTJBUWFxorP/2gAIAQMBAT8BtoJyCi6raHZCj2Wh9hK8auF+c3//xAAjEQABAgILAAAAAAAAAAAAAAABAgMAIQQQERQ0U3KRsbLw/9oACAECAQE/AW2gpoymPWcxdKTnjYQrEK1Dsqr/xAAgEAABAwIHAAAAAAAAAAAAAAACAAERAzEQMlFxkdHx/9oACAEBAAY/AnMmveNPYWQuCVHfrD//xAAcEAACAgIDAAAAAAAAAAAAAAABESGRABBxwfD/2gAIAQEAAT8hUAKABsuEpVZ43va//9oADAMBAAIAAwAAABC6v//EABkRAQEBAAMAAAAAAAAAAAAAAAERIRDR8f/aAAgBAwEBPxBhBR2imQANLGRFQwEed15y/8QAGhEBAQACAwAAAAAAAAAAAAAAAREQIVHB8P/aAAgBAgEBPxAuBegsJbV1sZq8CxH1PWaH/8QAGhABAQACAwAAAAAAAAAAAAAAAREQITGhsf/aAAgBAQABPxCrEETtu1UQSOSsVY2dV5j/AP/Z"}
};
int main(){try{
    unsigned passed=0,rejected=0;
    for(auto& p:pairs){
        auto bytes=decode64(p.progressive);
        auto expected=cpv::decode_jpeg(decode64(p.baseline));
        auto actual=cpv::decode_jpeg(bytes);
        require(actual.width==p.w&&actual.height==p.h&&expected.width==p.w&&expected.height==p.h,"progressive dimensions");
        require(actual.pixels==expected.pixels,"progressive vs baseline coefficient/pixel parity");
        ++passed;
        for(std::size_t n=0;n<bytes.size();++n){reject(Bytes(bytes.begin(),bytes.begin()+n));++rejected;}
        auto bad=bytes;
        for(std::size_t i=0;i+10<bad.size();++i)if(bad[i]==255&&bad[i+1]==218){
            unsigned length=unsigned(bad[i+2])*256+bad[i+3];
            bad[i+length+1]=0x34; // invalid Ah/Al progression
            reject(bad);++rejected;break;
        }
    }
    std::cout<<"Native progressive JPEG: "<<passed<<"/3 independent libjpeg pairs BGRA exact; "<<rejected<<" malformed/truncated rejected; architecture "<<cpv::build_architecture<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
