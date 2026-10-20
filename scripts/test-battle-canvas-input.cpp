#include "battle_canvas.h"
#include "fast/renderer3ds/single_screen_layout.h"
#include <cassert>
#include <array>
int main(){
    using namespace Fast::Renderer3ds;
    for(const auto r:{battle_canvas(),battle_moves_canvas()}){
    const SingleScreenElement e{1,{0,0,320,240},{r.x,r.y,r.width,r.height},0,true,true,false};
    const SingleScreenPage page{std::span<const SingleScreenElement>(&e,1)};
    for(auto dimensions:{std::array<float,2>{1000,720},{1280,720},{800,600}}){
        const auto top=FitScreenSurface(dimensions[0],dimensions[1],400,240,{});
        const auto rect=ElementRectangle(e,top.Width,top.Height);
        for(auto p:{SurfacePoint{1,1},SurfacePoint{160,120},SurfacePoint{319,239}}){
            auto mapped=page.HitTest(rect.X+p.X*rect.Width/320,
                rect.Y+p.Y*rect.Height/240,top.Width,top.Height);
            assert(mapped&&fabsf(mapped->NativePoint.X-p.X)<.001f&&
                fabsf(mapped->NativePoint.Y-p.Y)<.001f);
        }
        assert(!page.HitTest(rect.X-1,rect.Y,top.Width,top.Height));
        assert(!page.HitTest(0,0,top.Width,top.Height));
    }
    }
}
