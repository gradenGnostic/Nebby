#include "battle_canvas.h"
#include "battle_presentation.h"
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
    for(const auto page:{battle_modal_canvas(),battle_bag_canvas()}){
        const auto frame=battle_task_frame(page);
        assert(frame.x<page.x&&frame.y<page.y);
        assert(frame.x+frame.width>page.x+page.width);
        assert(frame.y+frame.height>page.y+page.height);
    }
    const auto ztouch=battle_z_touch_piece(),zvisual=battle_z_piece();
    assert(zvisual.destination.x>=ztouch.destination.x&&zvisual.destination.y>=ztouch.destination.y&&
           zvisual.destination.x+zvisual.destination.width<=ztouch.destination.x+ztouch.destination.width&&
           zvisual.destination.y+zvisual.destination.height<=ztouch.destination.y+ztouch.destination.height);
    assert(ztouch.source.x>=zvisual.source.x&&ztouch.source.y>=zvisual.source.y&&
           ztouch.source.x+ztouch.source.w<=zvisual.source.x+zvisual.source.w&&
           ztouch.source.y+ztouch.source.h<=zvisual.source.y+zvisual.source.h);
    const auto btouch=battle_back_touch_piece(),bvisual=battle_back_piece();
    assert(bvisual.destination.x>=btouch.destination.x&&bvisual.destination.y>=btouch.destination.y&&
           bvisual.destination.x+bvisual.destination.width<=btouch.destination.x+btouch.destination.width&&
           bvisual.destination.y+bvisual.destination.height<=btouch.destination.y+btouch.destination.height);
    for(unsigned i=0;i<6;i++){
        const auto r=i<4?battle_move_piece(i):i==4?ztouch:btouch;
        for(float u:{.05f,.5f,.95f})for(float v:{.05f,.5f,.95f}){
            float nx=0,ny=0;
            assert(battle_moves_hit(r.destination.x+u*r.destination.width,r.destination.y+v*r.destination.height,&nx,&ny));
            assert(fabsf(nx-(r.source.x+u*r.source.w))<.001f);
            assert(fabsf(ny-(r.source.y+v*r.source.h))<.001f);
            float matrix[12]={1,0,0,nx-160,0,1,0,120-ny,0,0,1,0};
            battle_piece_matrix(matrix,r);
            assert(fabsf((matrix[3]+160)/320-(r.destination.x+u*r.destination.width))<.001f);
            assert(fabsf((120-matrix[7])/240-(r.destination.y+v*r.destination.height))<.001f);
        }
        for(unsigned j=0;j<i&&i<4;j++){
            const auto d=battle_move_piece(j).destination;
            assert(r.destination.x>=d.x+d.width||d.x>=r.destination.x+r.destination.width||
                   r.destination.y>=d.y+d.height||d.y>=r.destination.y+r.destination.height);
        }
    }
    float nx,ny;assert(!battle_moves_hit(.5f,.2f,&nx,&ny));
    for(unsigned i=0;i<4;i++){
        const auto cell=battle_move_piece(i),z=battle_z_card_piece(i);
        assert(z.destination.x==cell.destination.x);
        assert(z.destination.width==cell.destination.width);
        assert(z.destination.y>=cell.destination.y);
        assert(z.destination.y+z.destination.height<=cell.destination.y+cell.destination.height);
        const float x=z.destination.x+.5f*z.destination.width;
        const float y=z.destination.y+.5f*z.destination.height;
        assert(battle_z_hit(x,y,1u<<i,&nx,&ny));
        assert(fabsf(nx-(z.source.x+.5f*z.source.w))<.001f);
        assert(fabsf(ny-(z.source.y+.5f*z.source.h))<.001f);
        assert(!battle_z_hit(x,y,0u,&nx,&ny));
        for(unsigned j=0;j<i;j++){
            const auto other=battle_z_card_piece(j).destination;
            assert(z.destination.x>=other.x+other.width||other.x>=z.destination.x+z.destination.width||
                   z.destination.y>=other.y+other.height||other.y>=z.destination.y+z.destination.height);
        }
    }
}
