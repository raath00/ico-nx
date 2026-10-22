/* Test the actual shader predicate and the intentional rounding tradeoff. */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "shader_consts.h"
#include "hlsl_shim.h"
#include "gs_math.hlsli"
#include "../gpu/fx_filter.hlsli"
void ico_nx_test_blur_aux1(IcoDrawCB *cb);

int main(void)
{
    const uint flags=NX_FXF_FILTERABLE|16u|32u|64u;
    assert(!nx_fx_linear_ok(flags&~NX_FXF_FILTERABLE,TEXFMT_RGBA32,0,1024,1024,960,540,0));
    assert(nx_fx_linear_ok(flags,TEXFMT_RGBA32,0,1024,1024,960,540,0));
    assert(nx_fx_linear_ok(flags,TEXFMT_RGBA32,257,1024,512,960,512,8));
    assert(!nx_fx_linear_ok(flags,TEXFMT_RGB24,0,1024,512,960,512,0));
    assert(!nx_fx_linear_ok(flags,TEXFMT_RGBA16,0,1024,512,960,512,0));
    assert(!nx_fx_linear_ok(flags&~32u,TEXFMT_RGBA32,0,1024,512,960,512,0));
    assert(!nx_fx_linear_ok(flags&~64u,TEXFMT_RGBA32,0,1024,512,960,512,0));
    assert(!nx_fx_linear_ok(flags&~16u,TEXFMT_RGBA32,0,1024,512,960,512,0));
    assert(!nx_fx_linear_ok(flags|1024u,TEXFMT_RGBA32,0,1024,512,960,512,0));
    assert(!nx_fx_linear_ok(flags,TEXFMT_RGBA32,258,1024,512,960,512,0));
    assert(!nx_fx_linear_ok(flags,TEXFMT_RGBA32,0,960,512,960,512,1));
    assert(!nx_fx_linear_ok(flags,TEXFMT_RGBA32,0,1024,511,960,512,0));
    assert(!nx_fx_linear_ok(flags,TEXFMT_RGBA32,0,1024,512,960,512,-1));
    assert(!nx_fx_linear_ok(flags,TEXFMT_RGBA32,0,1024,512,0,512,0));

    IcoDrawCB cb={0};
    cb.param[0]=10;cb.param[1]=20;cb.param[2]=1010;cb.param[3]=520;
    cb.tex[0]=1024;cb.tex[1]=512;cb.tex[2]=960;cb.tex[3]=540;
    cb.scale[0]=1.25f;cb.scale[1]=2;
    ico_nx_test_blur_aux1(&cb);
    assert(cb.aux1[2]==1280&&cb.aux1[3]==1024); // Logical size retained before reuse.
    assert(cb.tex[0]==1.0f/960&&cb.tex[1]==1.0f/540);
    float rx,ry;memcpy(&rx,&cb.aux1[0],sizeof(rx));memcpy(&ry,&cb.aux1[1],sizeof(ry));
    assert(rx==1.0f/1000&&ry==1.0f/500);

    /* Ideal sampler's one rounded sum vs GS's three truncated lerps.
     * This bounds the numerical model, not every driver's filter precision. */
    uint seed=7;
    for(unsigned n=0;n<1000000;n++){
        unsigned v[6];
        for(int i=0;i<6;i++){seed=seed*1664525u+1013904223u;v[i]=seed>>24;}
        unsigned x=v[4]&15u,y=v[5]&15u;
        unsigned top=(v[0]*(16-x)+v[1]*x)>>4;
        unsigned bottom=(v[2]*(16-x)+v[3]*x)>>4;
        unsigned gs=(top*(16-y)+bottom*y)>>4;
        unsigned hw=(v[0]*(16-x)*(16-y)+v[1]*x*(16-y)+v[2]*(16-x)*y+v[3]*x*y+128)>>8;
        assert(hw>=gs&&hw-gs<=2);
    }
    puts("PASS: hardware FX filter capability/addressing guards and ideal rounding error <= 2/255");
    return 0;
}
