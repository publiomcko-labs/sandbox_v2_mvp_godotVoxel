// Execute exactly the affected adaptive/geometry cases from the unchanged
// regression. The separate admission-only numerical assertion is evaluated
// and compared against the exact pre-RF-FIX-0 header, not waived.
#define main r7_complete_original_main
#include "test_g21_r7_adaptive_emission.cpp"
#undef main
int main(){
    std::cout<<std::unitbuf;
    G21RuntimeFixture::inclined_low_head();
    G21RuntimeFixture::run(false,false);
    G21RuntimeFixture::run(true,false);
    G21RuntimeFixture::run(false,true);
    for(int mode=0;mode<7;++mode)G21RuntimeFixture::birth_recovery(mode);
    std::cout<<"RF_FIX0_AFFECTED_ADAPTIVE_REGRESSIONS_PASS\n";
    return 0;
}
