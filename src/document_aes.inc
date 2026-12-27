// ISO 32000-2, 7.6.4. Read-only standard security handler for documents
// authorising ordinary viewing with the empty user password. No owner path.
namespace pdf_access {
using Block = std::array<uint8_t,16>;
constexpr uint8_t twice(uint8_t v) { return uint8_t((v<<1) ^ ((v&128)?0x11b:0)); }
struct Boxes {
    std::array<uint8_t,256> sub{}, inverse{};
    constexpr Boxes() {
        // FIPS 197 SubBytes, enumerating nonzero field elements by powers of 3.
        std::array<uint8_t,256> powers{};
        powers[0]=1;
        for (size_t i=1;i<256;++i) powers[i]=powers[i-1]^twice(powers[i-1]);
        sub[0]=0x63;
        for (size_t i=0;i<255;++i) {
            auto x=powers[255-i];
            sub[powers[i]]=uint8_t(0x63^x^std::rotl(x,1)^std::rotl(x,2)^std::rotl(x,3)^std::rotl(x,4));
        }
        for (size_t i=0;i<256;++i) inverse[sub[i]]=uint8_t(i);
    }
};
inline constexpr Boxes boxes{};
struct Cipher {
    // A block is stored in AES column-major order.
    std::array<Block,15> keys{};
    U rounds{};
    explicit Cipher(B key) {
        check(key.size()==16 || key.size()==32);
        rounds=key.size()==16?10:14;
        const U stride=U(key.size()/4);
        uint8_t rc=1;
        for(U i=0;i<4*(rounds+1);++i) {
            auto *word=keys[i/4].data()+4*(i%4);
            if(i<stride) {
                std::memcpy(word,key.data()+4*i,4);
                continue;
            }
            const auto *prev=keys[(i-1)/4].data()+4*((i-1)%4);
            const auto *base=keys[(i-stride)/4].data()+4*(i%4);
            for(U j=0;j<4;++j) {
                auto v=prev[j];
                if(i%stride==0)v=boxes.sub[prev[(j+1)%4]];
                else if(stride==8 && i%8==4)v=boxes.sub[v];
                word[j]=base[j]^v;
            }
            if(i%stride==0) { word[0]^=rc; rc=twice(rc); }
        }
    }
    static void add(Block &a,const Block &b) {
        for(U i=0;i<16;++i)a[i]^=b[i];
    }
    template<bool reverse> static void mix(Block &a) {
        for(U i=0;i<16;i+=4) {
            auto p=a.data()+i;
            if constexpr (reverse) {
                auto u=twice(twice(p[0]^p[2])),v=twice(twice(p[1]^p[3]));
                p[0]^=u; p[2]^=u; p[1]^=v; p[3]^=v;
            }
            uint8_t first=p[0], all=p[0]^p[1]^p[2]^p[3];
            for(U j=0;j<3;++j)p[j]^=all^twice(p[j]^p[j+1]);
            p[3]^=all^twice(p[3]^first);
        }
    }
    template<bool reverse> void apply(Block &a) const {
        const auto& table=reverse?boxes.inverse:boxes.sub;
        add(a,keys[reverse?rounds:0]);
        for(U r=1;r<=rounds;++r) {
            Block t=a;
            for(U i=0;i<16;++i)
                a[i]=table[t[(i+(reverse?12:4)*(i%4))%16]];
            if constexpr (!reverse) if(r!=rounds)mix<false>(a);
            add(a,keys[reverse?rounds-r:r]);
            if constexpr (reverse) if(r!=rounds)mix<true>(a);
        }
    }
    void open(std::span<uint8_t> data,Block prev={}) const {
        check(data.size()%16==0);
        for(size_t i=0;i<data.size();i+=16) {
            Block b;
            std::memcpy(b.data(),data.data()+i,16);
            auto next=b;
            apply<true>(b);
            add(b,prev);
            std::memcpy(data.data()+i,b.data(),16);
            prev=next;
        }
    }
    void stream(Bytes& data) const {
        check(data.size()>=32 && data.size()%16==0);
        Block iv;
        std::memcpy(iv.data(),data.data(),16);
        open(std::span(data).subspan(16),iv);
        U n=data.back();
        check(n && n<=16);
        for(U i=0;i<n;++i)check(data[data.size()-1-i]==n);
        data.resize(data.size()-n);
        data.erase(data.begin(),data.begin()+16);
    }
};

// Algorithm 2.B with the empty user password. The user entry is omitted
// in the user branch. The 8-byte validation and key salts are distinct.
static std::array<uint8_t,32> userHash(B salt) {
    check(salt.size()==8);
    std::array<uint8_t,64> k{};
    std::array<uint8_t,4096> e;
    auto n=sha2_bytes(salt,256,k);
    U round=0;
    do {
        Cipher cipher(B(k).first(16));
        Block chain;
        std::memcpy(chain.data(),k.data()+16,16);
        for(size_t i=0;i<n*64;i+=16) {
            for(size_t j=0;j<16;++j)chain[j]^=k[i%n+j];
            cipher.apply<false>(chain);
            std::memcpy(e.data()+i,chain.data(),16);
        }
        U choice=0;
        for(U i=0;i<16;++i)choice+=e[i];
        constexpr unsigned sizes[]={256,384,512};
        n=sha2_bytes(B(e).first(n*64),sizes[choice%3],k);
        ++round;
        if(round>=64 && U(chain.back())<=round-32)break;
    } while(round<287);
    std::array<uint8_t,32> result;
    std::copy_n(k.begin(),32,result.begin());
    return result;
}

static Cipher standard(S dict,S user,int32_t permissions,bool metadata) {
    check(user.size()==48 && fieldOf(dict,"/Length")=="256");
    const auto name=fieldOf(dict,"/StmF");
    check(!name.empty() && name.starts_with('/') && name!="/Identity" && name==fieldOf(dict,"/StrF"));
    auto filter=fieldOf(fieldOf(dict,"/CF"),name);
    auto length=fieldOf(filter,"/Length"),event=fieldOf(filter,"/AuthEvent");
    check(fieldOf(filter,"/CFM")=="/AESV3" && (length.empty()||length=="32"||length=="256") &&
          (event.empty()||event=="/DocOpen"));
    auto wrapped=textString(fieldOf(dict,"/UE")),proof=textString(fieldOf(dict,"/Perms"));
    check(wrapped.size()==32 && proof.size()==16 && textString(fieldOf(dict,"/OE")).size()==32);
    auto expected=userHash(bytes(user).subspan(32,8));
    U mismatch=0;
    for(U i=0;i<32;++i)mismatch|=expected[i]^uint8_t(user[i]);
    check(!mismatch);
    auto wrapping=userHash(bytes(user).last(8));
    Bytes plain(wrapped.begin(),wrapped.end());
    Cipher(wrapping).open(plain);
    Cipher cipher(plain);
    Block p;
    std::memcpy(p.data(),proof.data(),16);
    cipher.apply<true>(p);
    for(U i=0;i<4;++i)check(p[i]==uint8_t(U(permissions)>>(8*i)) && p[4+i]==255);
    check(p[8]==(metadata?'T':'F') && p[9]=='a' && p[10]=='d' && p[11]=='b');
    return cipher;
}
} // namespace pdf_access
