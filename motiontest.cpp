#include "motion.hpp"
#include <cassert>
#include <iostream>
int main(){
    Tween t;
    assert(!t.advance(0));
    for(unsigned ms:{0,90,120,155}){
        t.run(0,1,123,ms);
        double last=0;
        for(unsigned n=0;n<200;++n){
            double v=t.value(123+n);
            assert(v>=last&&v<=1&&inset(v)>=0&&inset(v)<=4);
            last=v;
            assert(t.advance(123+n)==(n<ms));
        }
        assert(last==1&&inset(last)==0);
        t.aim(0,400,ms);
        for(unsigned n=0;n<200;++n){
            double v=t.value(400+n);
            assert(v<=last&&v>=0);
            last=v;
        }
        assert(last==0&&inset(last)==4);
    }
    t.run(0,1,900,120);
    assert(t.value(960)==.5);
    t.aim(0,960,90);
    assert(t.value(960)==.5&&t.value(975)<.5);
    assert(!t.advance(976,false)&&t.value(976)==0);
    t.run(0,1,989,100);
    assert(!t.advance(3400)&&t.value(3400)==1);
    std::cout<<"Motion: interpolation, bounds, reversal, reduced motion and delayed ticks OK\n";
}
