#include "moon_single_screen_recipes.h"
#include <array>
#include <cassert>
#include <cstdio>

using namespace MoonSingleScreen;
using namespace Fast::Renderer3ds;
static void near(float a,float b){assert(std::fabs(a-b)<.001f);}
static void region(ScreenRegion r,float x,float y,float w,float h){
    near(r.X,x);near(r.Y,y);near(r.Width,w);near(r.Height,h);
}
int main(){
    const auto field=PresentationRecipe(NormalSingleScreen);
    assert(field.Id==RecipeId::Field&&!field.Lower.Visible&&!field.Lower.Interactive);
    region(field.Top.Destination,0,0,1,1);
    const auto modal=PresentationRecipe(BottomPanel);
    assert(modal.Id==RecipeId::FullMenu&&modal.Lower.Visible&&modal.Lower.Interactive&&modal.LowerOpaque);
    region(modal.Lower.Destination,0,0,1,1);
    const auto party=PresentationRecipe(PartySummary);
    assert(party.Id==RecipeId::PartyMenu&&party.Lower.Visible&&party.Lower.Interactive&&party.LowerOpaque);
    region(party.Lower.Destination,0,0,1,1);
    const auto bag=PresentationRecipe(BagItems);
    assert(bag.Id==RecipeId::BagMenu&&bag.Lower.Visible&&bag.Lower.Interactive&&bag.LowerOpaque);
    region(bag.Lower.Destination,0,0,1,1);
    const auto xmenu=PresentationRecipe(XMenu);
    assert(xmenu.Id==RecipeId::NativeXMenu&&!xmenu.Lower.Visible&&!xmenu.Lower.Interactive);
    const auto rotom=PresentationRecipe(FieldRotom);
    assert(rotom.Id==RecipeId::FieldRotomStage&&rotom.Lower.Visible&&rotom.Lower.Interactive&&rotom.LowerOpaque);
    region(rotom.Top.Destination,0,0,1,1);
    region(rotom.Lower.Destination,.018f,.025f,.27f,.36f);
    const auto dual=PresentationRecipe(DualScreen);
    assert(dual.Lower.Visible&&dual.Lower.Interactive&&!dual.LowerOpaque);
    region(dual.Top.Destination,0,0,1,.5f);region(dual.Lower.Destination,0,.5f,1,.5f);
    for(auto mode:{BattleOverlay,NativePage,BattleRoot}){
        const auto r=PresentationRecipe(mode);
        region(r.Lower.Destination,.59f,.48f,.39f,.50f);
        assert(r.Lower.Visible&&r.LowerOpaque);
        assert(r.Lower.Interactive==(mode==BattleOverlay));
    }
    assert(PresentationRecipe(static_cast<Mode>(99)).Id==RecipeId::OriginalDual);
    for(auto mode:{DualScreen,NormalSingleScreen,BottomPanel,PartySummary,BagItems,XMenu,FieldRotom,BattleOverlay,NativePage,BattleRoot}){
        const auto recipe=PresentationRecipe(mode);
        const SingleScreenPage page{std::span<const SingleScreenElement>(&recipe.Lower,1)};
        for(auto size:{std::array<float,2>{1280,720},{1000,720},{800,600},{720,1280}}){
            auto rect=ElementRectangle(recipe.Lower,size[0],size[1]);
            assert(rect.Width>0&&rect.Height>0);
            const auto hit=page.HitTest(rect.X+rect.Width/2,rect.Y+rect.Height/2,size[0],size[1]);
            assert(bool(hit)==(recipe.Lower.Visible&&recipe.Lower.Interactive));
            if(hit){near(hit->NativePoint.X,160);near(hit->NativePoint.Y,120);}
            assert(!page.HitTest(rect.X-1,rect.Y,size[0],size[1]));
        }
    }
    for(uint32_t nativePage:{0u,1u,2u,3u,4u,5u,6u,7u,8u,9u,10u,11u,255u}){
        const auto recipe=NativeBattleRecipe(nativePage);
        const auto canvas=battle_page_canvas(nativePage==7?1:nativePage);
        if(nativePage==1||nativePage==2||nativePage==7)
            region(recipe.Controls.Destination,canvas.x,canvas.y,canvas.width,canvas.height);
        else if(nativePage>=3&&nativePage<=5){
            region(recipe.Controls.Destination,canvas.x,canvas.y,canvas.width,canvas.height);
        }else if(nativePage==8){
            const auto info=battle_info_canvas();
            region(recipe.Controls.Destination,info.x,info.y,info.width,info.height);
        }else if(nativePage==9){
            const auto task=battle_modal_canvas();
            region(recipe.Controls.Destination,task.x,task.y,task.width,task.height);
        }else if(nativePage==10||nativePage==11){
            const auto bag=battle_bag_canvas();
            region(recipe.Controls.Destination,bag.x,bag.y,bag.width,bag.height);
        }else {
            assert(recipe.Id==BattleRecipeId::NativeFallback);
            region(recipe.Controls.Destination,0,0,1,1);
        }
        const SingleScreenPage page{std::span<const SingleScreenElement>(&recipe.Controls,1)};
        for(auto size:{std::array<float,2>{1280,720},{1000,720},{800,600}}){
            const auto top=FitScreenSurface(size[0],size[1],400,240,{});
            const auto transform=ElementTransform(recipe.Controls,top.Width,top.Height);
            assert(transform);
            for(auto point:{SurfacePoint{1,1},SurfacePoint{160,120},SurfacePoint{319,239}}){
                const auto target=transform->Apply(point);
                const auto hit=page.HitTest(target.X,target.Y,top.Width,top.Height);
                assert(hit);near(hit->NativePoint.X,point.X);near(hit->NativePoint.Y,point.Y);
            }
        }
    }
    puts("Moon recipes: existing layout parity, unknown-mode fallback and render/touch roundtrips pass");
}
