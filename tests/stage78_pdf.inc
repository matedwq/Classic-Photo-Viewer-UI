// Native controls for ASCII85 + Flate pages and unembedded base fonts.
// No text, font program or image data from the reported files.
void pdf78(){
    auto reject=[](const Bytes& b,bool padded){
        try{(void)deflate::inflate_pdf_stream(b,8192,padded);}
        catch(const std::runtime_error&){return;}
        throw std::runtime_error("Unexpected PDF Flate acceptance");
    };
    auto body=bytes("BT /F 18 Tf 6 23 Td (Mi) Tj /B 18 Tf (ix) Tj ET /Empty Do");
    for(unsigned n=0;n<4;++n){
        body.push_back(' ');
        auto z=deflate::encode_zlib(body,1,deflate::BlockMode::stored);
        auto end=z.size();
        while(z.size()%4)z.push_back(0);
        check(deflate::inflate_pdf_stream(z,body.size(),true)==body,"ASCII85 aligned PDF");
        if(end!=z.size()){
            reject(z,false);
            auto bad=z;
            bad.back()=1;
            reject(bad,true);
            bad=z;
            bad[end-1]^=1;
            reject(bad,true);
        }
        auto extra=z;
        extra.resize(z.size()+4);
        reject(extra,true);

        std::string encoded;
        for(std::size_t j=0;j<z.size();j+=4){
            std::uint32_t block=0;
            for(unsigned k=0;k<4;++k)block=(block<<8)|z[j+k];
            char group[5];
            for(unsigned k=5;k;--k){group[k-1]=char('!'+block%85);block/=85;}
            encoded.append(group,5);
        }
        auto file=bytes(std::string(R"(%PDF-1.4
1 0 obj <</Type/Catalog/Pages 2 0 R>>endobj
2 0 obj <</Type/Pages/Kids[3 0 R]/Count 1/MediaBox[0 0 110 64]>>endobj
3 0 obj <</Type/Page/Contents 4 0 R/Resources<</Font<</F 5 0 R/B 6 0 R>>/XObject<</Empty 7 0 R>>>>>>endobj
4 0 obj <</Filter[/ASCII85Decode/FlateDecode]>>stream
)")+encoded+R"(~>
endstream
endobj
5 0 obj <</Type/Font/Subtype/Type1/BaseFont/Helvetica/Encoding/WinAnsiEncoding>>endobj
6 0 obj <</Type/Font/Subtype/Type1/BaseFont/Helvetica-Bold/Encoding/WinAnsiEncoding>>endobj
7 0 obj <</Type/XObject/Subtype/Image/Width 0/Height 0/Filter/JPXDecode/Length 0>>stream
endstream
endobj
%%EOF)");
        std::shared_ptr<SvgPage> page;
        auto scene=parse_scene(file);
        auto image=scene.prepare(0,0,&page);
        check(page && page->assets.outlines.size()==3 && page->text.size()==2,"Base font outlines");
        check(*std::min_element(image.pixels.begin(),image.pixels.end())<100,"Visible base font");
        auto poster=scene.poster(96);
        check(poster.width==96 && *std::min_element(poster.pixels.begin(),poster.pixels.end())<200,"PDF font thumbnail");
        auto tile=viewport::vector_region(*page,{image.width,image.height,4,35,140,67},{});
        for(unsigned y=0;y<tile.height;++y){
            auto row=tile.pixels.data()+4*y*tile.width;
            check(std::equal(row,row+4*tile.width,image.pixels.data()+4*((y+35)*image.width+4)),"PDF base font zoom");
        }
    }
}
