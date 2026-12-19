#pragma once
#include "battle_canvas.h"
#include "battle_presentation.h"
#include "fast/renderer3ds/single_screen_layout.h"

// Moon's verified existing presentation policies, independent of SDL, a GPU,
// guest memory or platform input. Recipes do not discover state from pixels.
namespace MoonSingleScreen {
enum Mode:uint32_t { DualScreen=0,NormalSingleScreen=1,BottomPanel=2,BattleOverlay=3,NativePage=4,BattleRoot=5,FieldRotom=6,PartySummary=7,BagItems=8,XMenu=9 };
enum class RecipeId { OriginalDual, Field, FullMenu, PartyMenu, BagMenu, FieldRotomStage, LegacyBattleOverlay, NativePage, LegacyBattleRoot, NativeXMenu };
struct ScreenRecipe {
    RecipeId Id;
    Fast::Renderer3ds::SingleScreenElement Top;
    Fast::Renderer3ds::SingleScreenElement Lower;
    bool LowerOpaque;
};
inline ScreenRecipe PresentationRecipe(Mode mode) {
    using namespace Fast::Renderer3ds;
    // Native screen bounds, not host framebuffer dimensions or screenshots.
    ScreenRecipe recipe{RecipeId::Field,
        {1,{0,0,400,240},{},0,true,false,true},
        {2,{0,0,320,240},{.59f,.48f,.39f,.50f},1,false,false,true},true};
    switch(mode) {
        case DualScreen:
            recipe.Id=RecipeId::OriginalDual;
            recipe.Top.Destination={0,0,1,.5f};
            recipe.Lower.Destination={0,.5f,1,.5f};
            recipe.Lower.Visible=recipe.Lower.Interactive=true;
            recipe.LowerOpaque=false;
            break;
        case BottomPanel:
        case PartySummary:
        case BagItems:
            // Full-height, aspect-preserved menu stage. Party summary and Bag
            // item selection keep their own stage identity for host framing,
            // but both remain the real retail lower screen: no snapshot,
            // inventory, party member or summary value is synthesized here.
            recipe.Id=mode==PartySummary?RecipeId::PartyMenu:
                mode==BagItems?RecipeId::BagMenu:RecipeId::FullMenu;
            recipe.Lower.Destination={0,0,1,1};
            recipe.Lower.Visible=recipe.Lower.Interactive=true;
            recipe.LowerOpaque=true;
            break;
        case XMenu:
            recipe.Id=RecipeId::NativeXMenu;
            recipe.Top.Destination={0,0,1,1};
            recipe.Lower.Visible=recipe.Lower.Interactive=false;
            recipe.LowerOpaque=true;
            break;
        case FieldRotom:
            // Rotom Dex/minimap: the real lower screen, detached from the
            // top-left corner. PreserveAspect keeps the map and icons crisp.
            recipe.Id=RecipeId::FieldRotomStage;
            recipe.Lower={2,{0,0,320,240},{.018f,.025f,.27f,.36f},1,true,true,true};
            break;
        case BattleOverlay:
            recipe.Id=RecipeId::LegacyBattleOverlay;
            recipe.Lower.Visible=recipe.Lower.Interactive=true;
            break;
        case NativePage:
            recipe.Id=RecipeId::NativePage;
            recipe.Lower.Visible=true;
            break;
        case BattleRoot:
            recipe.Id=RecipeId::LegacyBattleRoot;
            recipe.Lower.Visible=true;
            break;
        case NormalSingleScreen: break;
        default:
            // An unrecognized composition mode must not hide a menu or invent
            // input geometry. Keep both original screens usable.
            return PresentationRecipe(DualScreen);
    }
    return recipe;
}

enum class BattleRecipeId { Commands, Moves, NativeFallback };
struct BattlePageRecipe {
    BattleRecipeId Id;
    Fast::Renderer3ds::SingleScreenElement Controls;
};
inline BattlePageRecipe NativeBattleRecipe(uint32_t page) {
    // Native page identity selects presentation only. Move-card touch uses the
    // piecewise recipe; task/info pages use their fitted native canvas. Unknown
    // pages keep the original full canvas, never invented party/item hitboxes.
    BattleCanvas canvas={0,0,1,1};
    auto id=BattleRecipeId::NativeFallback;
    if(page==1||page==7) {canvas=battle_page_canvas(1);id=BattleRecipeId::Commands;}
    else if(page==2) {canvas=battle_page_canvas(2);id=BattleRecipeId::Moves;}
    else if(page>=3&&page<=5) canvas=battle_page_canvas(page);
    else if(page==8) canvas=battle_info_canvas();
    else if(page==9) canvas=battle_modal_canvas();
    else if(page==10||page==11) canvas=battle_bag_canvas();
    return {id,{3,{0,0,320,240},{canvas.x,canvas.y,canvas.width,canvas.height},
                1,true,true,false}};
}
} // namespace MoonSingleScreen
