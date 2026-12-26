#pragma once
#include <charconv>
#include <type_traits>
#if defined(__APPLE__)
#include <cerrno>
#include <cstdlib>
#include <xlocale.h>
#endif

namespace cpv {
// Apple libc++ does not provide floating-point from_chars on all supported
// SDKs. Keep numeric parsing local to the field and independent of user locale.
template<class T,class... Options>
inline std::from_chars_result read_number(const char* first,const char* last,T& value,Options... options){
#if defined(__APPLE__)
    if constexpr(std::is_floating_point_v<T>){
        static_assert(sizeof...(options)==0);
        static locale_t numeric=newlocale(LC_NUMERIC_MASK,"C",nullptr);
        if(!numeric||first==last||*first=='+'||static_cast<unsigned char>(*first)<=32)
            return {first,std::errc::invalid_argument};
        char buffer[1025];
        std::size_t n=0;
        for(;first+n!=last&&n<sizeof(buffer)-1;++n){
            auto c=first[n];
            if((c<'0'||c>'9')&&c!='-'&&c!='+'&&c!='.'&&c!='e'&&c!='E'&&
               c!='n'&&c!='N'&&c!='a'&&c!='A'&&c!='i'&&c!='I'&&c!='f'&&c!='F'&&
               c!='t'&&c!='T'&&c!='y'&&c!='Y')break;
            buffer[n]=c;
        }
        buffer[n]=0;
        char* end=nullptr;
        int saved=errno;errno=0;
        T result;
        if constexpr(std::is_same_v<T,float>)result=strtof_l(buffer,&end,numeric);
        else result=strtod_l(buffer,&end,numeric);
        bool overflow=errno==ERANGE;
        errno=saved;
        if(end==buffer)return {first,std::errc::invalid_argument};
        if(overflow||(end==buffer+n&&n==sizeof(buffer)-1&&first+n!=last))
            return {first+(end-buffer),std::errc::result_out_of_range};
        value=result;
        return {first+(end-buffer),{}};
    }else
#endif
        return std::from_chars(first,last,value,options...);
}
}
