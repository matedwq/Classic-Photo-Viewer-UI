    // One structure load separates all sixteen alpha bytes.
    while(n>=64){
        auto pixels=vld4q_u8(p);
        if(vminvq_u8(pixels.val[3])!=255)return true;
        p+=64;n-=64;
    }
