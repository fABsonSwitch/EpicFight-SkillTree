#include "EpicFightApi.h"
#include "Loot.h"
#include "Operator.h"
#include "ll/api/command/CommandHandle.h"
#include "ll/api/command/CommandRegistrar.h"
#include "ll/api/event/command/ServerCommandRegisterEvent.h"
#include "mc/server/commands/CommandOrigin.h"
#include "mc/server/commands/CommandOutput.h"
#include "mc/server/commands/CommandPermissionLevel.h"
#include "mc/server/commands/CommandSelector.h"
#include "ll/api/memory/Hook.h"
#include "mc/util/Random.h"
#include "mc/world/level/Level.h"
#include "mc/world/level/storage/GameRules.h"
#include "mc/world/item/ItemStack.h"
#include "mc/world/level/storage/loot/LootTable.h"
#include "mc/world/level/storage/loot/LootTableContext.h"
#include "mc/world/Container.h"
#include "ll/api/mod/RegisterHelper.h"
#include "ll/api/mod/NativeMod.h"
#include "TreeLayout.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/input/KeyInputEvent.h"
#include "ll/api/event/input/MouseInputEvent.h"
#include "ll/api/event/render/UIRenderEvent.h"
#include "mc/client/gui/GuiData.h"
#include "mc/client/gui/screens/UIScene.h"
#include "mc/client/gui/screens/ScreenView.h"
#include "mc/client/gui/CaretMeasureData.h"
#include "mc/client/gui/TextMeasureData.h"
#include "mc/client/game/IClientInstance.h"
#include "mc/client/player/LocalPlayer.h"
#include "mc/deps/minecraft_renderer/renderer/TexturePtr.h"
#include "mc/deps/core/file/PathView.h"
#include "mc/deps/minecraft_renderer/renderer/BedrockTextureData.h"
#include "mc/deps/core/string/HashedString.h"
#include "mc/deps/core/resource/ResourceLocation.h"
#include "mc/deps/minecraft_renderer/resources/ServerTexture.h"
#include "mc/deps/input/RectangleArea.h"
#include "mc/deps/audio/SoundPlayerInterface.h"
#include <mutex>
#include <fstream>
#include <atomic>
#include <vector>
#include "mc/server/ServerPlayer.h"
#include "mc/legacy/ActorRuntimeID.h"
#include "mc/world/attribute/AttributeInstanceConstRef.h"
#include "mc/world/attribute/AttributeInstance.h"
#include "mc/world/actor/player/Player.h"
#include <Windows.h>
#include <cctype>
#include <optional>

namespace trees {
static EpicFightApi const* api;
static auto& log() { return ll::mod::NativeMod::current()->getLogger(); }

struct Save {
    Progress p;
    std::string tag;
};
static std::optional<Save> loadPlayer(Player& player) {
    Save save;
    for (auto const& tag : player.getTags()) {
        if (!tag.starts_with("epicskills.")) continue;
        if (!save.tag.empty() || !save.p.decode(tag)) return {};
        save.tag = tag;
    }
    return save;
}
// Keep the previous record until the server accepts the replacement.
static bool replaceTag(Player& player, std::string const& before, std::string const& after) {
    if (before == after) return true;
    if (!after.empty() && !player.addTag(after)) return false;
    if (!before.empty() && !player.removeTag(before)) {
        if (!after.empty()) player.removeTag(after);
        return false;
    }
    return true;
}
static int level(Player& player) {
    auto attr = player.getAttribute(Player::LEVEL());
    return attr.mPtr ? int(attr.mPtr->mCurrentValue) : -1;
}
static int64_t xp(Player& player) {
    auto n = level(player);
    if (n<0 || n>1000000) return -1;
    return baseXp(n)+player.getXpEarnedAtCurrentLevel();
}
static bool setXp(Player& player, int64_t target) {
    int before = level(player);
    if (before<0 || target<0 || target>baseXp(1000001)) return false;
    int low=0, high=1000001;
    while (low+1<high) {
        int mid=(low+high)/2;
        if (baseXp(mid)>target) high=mid;
        else low=mid;
    }
    if (low!=before) player.addLevels(low-before);
    (void)player.setXpEarnedAtCurrentLevel(int(target-baseXp(low)));
    return xp(player)==target;
}
static std::string title(int index) {
    std::string text(nodes[index].skill);
    text.erase(0,text.find(':')+1);
    bool cap=true;
    for (char& c:text) {
        if (c=='_') c=' ';
        else if (cap) c=char(std::toupper(static_cast<unsigned char>(c)));
        cap=c==' ';
    }
    return text;
}
static bool convert(Player& player,int expected) {
    auto save=loadPlayer(player);
    if (!save || save->p.price!=expected) return false;
    auto before=xp(player);
    if (!save->p.convert(before)) return false;
    auto next=save->p.encode();
    if (!replaceTag(player,save->tag,next)) return false;
    if (!setXp(player,before-expected)) {
        setXp(player,before);
        replaceTag(player,next,save->tag);
        log().warn("Could not debit XP for an ability point");
        return false;
    }
    log().info("Converted {} XP, now {} AP",expected,save->p.points);
    return true;
}
static std::optional<Save> loadSkills(ServerPlayer& player,bool restore=false) {
    auto save=loadPlayer(player);
    if (!save) return {};
    for (int i=0;i<count;++i) {
        if (nodes[i].origin!=i) continue;
        if (api->hasSkill(&player,nodes[i].skill)) save->p.inherit(i);
        else if (restore && ((save->p.unlocked|save->p.inherited)&bit(i)))
            api->grantSkill(&player,nodes[i].skill,0);
    }
    return save;
}
static bool learn(ServerPlayer& player,int index) {
    auto save=loadSkills(player);
    if (!save || !save->p.learn(index)) return false;
    auto next=save->p.encode();
    if (!replaceTag(player,save->tag,next)) return false;
    if (!api->grantSkill(&player,nodes[index].skill,1)) {
        replaceTag(player,next,save->tag);
        log().warn("Epic Fight rejected {}",nodes[index].skill);
        return false;
    }
    log().info("Learned {} for {} AP",nodes[index].skill,nodes[index].cost);
    return true;
}
#include "TreeScreen.inl"
#include "Stones.inl"
#include "Commands.inl"
static void tick(ServerPlayer* player) {
    if (!api || !player || player->isClientSide()) return;
    static bool useHeld=false;
    bool use=(GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0;
    if (use && !useHeld && !screen::open && api->acceptsInput()) useStone(*player);
    useHeld=use;
    if (int(player->getDimensionId())==1) {
        auto save=loadPlayer(*player);
        if (save && !save->p.nether) {
            save->p.nether=true;
            if (replaceTag(*player,save->tag,save->p.encode())) {
                log().info("Unlocked Infernal Might");
                screen::notify(*player,1);
            }
        }
    }
    screen::onHost(*player);
}
static void kill(ServerPlayer* player,Actor* victim) {
    if (!player || !victim || victim->isClientSide()) return;
    dropStone(*victim);
    if (victim->getTypeName()!="minecraft:ender_dragon") return;
    auto save=loadPlayer(*player);
    if (save && !save->p.dragon) {
        save->p.dragon=true;
        if (replaceTag(*player,save->tag,save->p.encode())) log().info("Recorded Ender Dragon kill");
    }
}
class Mod {
public:
    static Mod& instance() { static Mod self; return self; }
    bool load() { return true; }
    bool enable() {
        auto dll=GetModuleHandleW(L"fABsEpicFight.dll");
        auto get=dll?reinterpret_cast<EpicFightGetApiFn>(GetProcAddress(dll,"EpicFight_GetApi")):nullptr;
        auto ext=get?get(1):nullptr;
        if (!ext || ext->version<1 || ext->structSize<sizeof(EpicFightApi) || !ext->grantSkill || !ext->revokeSkill ||
            !ext->setPlayerKill || !ext->setHostTick || !ext->acceptsInput || !ext->openEditor || !ext->setTreeOpen || !ext->equipped || !ext->hasSkill || !ext->changeSlot ||
            !ext->treeScreen || !ext->passiveSlot || !ext->providerActive || !ext->treeRequested) {
            log().error("Requires fABs Epic Fight with progression API v1");
            return false;
        }
        if (StoneChest::hook(true)!=0) return false;
        api=ext;
        screen::install();
        commands::subscribe();
        api->setHostTick(tick);
        api->setPlayerKill(kill);
        log().info("Registered {} trees and {} nodes",std::size(pages),count);
        return true;
    }
    bool disable() {
        if (api) {
            api->setHostTick(nullptr);
            api->setPlayerKill(nullptr);
            commands::unsubscribe();
            screen::uninstall();
            api=nullptr;
            return StoneChest::unhook(true);
        }
        return true;
    }
};
}
LL_REGISTER_MOD(trees::Mod, trees::Mod::instance());
