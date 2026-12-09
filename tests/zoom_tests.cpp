#include "zoom_model.hpp"
#include <iostream>
#include <stdexcept>
using namespace cpv::zoom_model;
void check(bool ok){if(!ok)throw std::runtime_error("zoom model test failed");}
int main(){try{
    for(double f:{0.00001,0.001,0.25,0.75,1.0}){
        check(from_position(0,f)==16.0&&from_position(100,f)==f);
        double previous=17;
        for(int i=0;i<=100;++i){
            auto z=from_position(i,f);check(z<previous&&z>=f&&z<=16);
            check(to_position(z,f)==i);previous=z;
        }
        check(apply_factor(f,0.8,f)==f);
        check(apply_factor(16,1.25,f)==16);
        check(to_position(0,f)==100&&to_position(100,f)==0);
    }
    std::cout<<"Zoom model: endpoints, monotonic scale, 505 inverse mappings and bounds PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
