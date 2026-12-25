/* Test the actual upstream FX uniform builder. */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "shader_consts.h"
void ico_nx_test_blur_aux1(IcoDrawCB *cb);

int main(void)
{
    IcoDrawCB cb={0};
    cb.param[0]=10;cb.param[1]=20;cb.param[2]=1010;cb.param[3]=520;
    cb.tex[0]=1024;cb.tex[1]=512;cb.tex[2]=960;cb.tex[3]=540;
    cb.scale[0]=1.25f;cb.scale[1]=2;
    ico_nx_test_blur_aux1(&cb);
    assert(cb.aux1[2]==1280&&cb.aux1[3]==1024); // Logical size retained before reuse.
    assert(cb.tex[0]==1024&&cb.tex[1]==512);
    float rx,ry;memcpy(&rx,&cb.aux1[0],sizeof(rx));memcpy(&ry,&cb.aux1[1],sizeof(ry));
    assert(rx==1.0f/1000&&ry==1.0f/500);

    /* Empty spans must not produce infinite reciprocals. */
    cb.param[2]=cb.param[0];
    cb.param[3]=cb.param[1];
    ico_nx_test_blur_aux1(&cb);
    assert(cb.aux1[0]==0&&cb.aux1[1]==0);

    /* Non-positive scales use the unscaled logical dimensions. */
    cb.scale[0]=0;
    cb.scale[1]=-1;
    ico_nx_test_blur_aux1(&cb);
    assert(cb.aux1[2]==1024&&cb.aux1[3]==512);

    puts("PASS: FX uniform reciprocals, logical dimensions and empty spans");
    return 0;
}
