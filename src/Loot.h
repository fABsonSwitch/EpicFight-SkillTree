#pragma once
#include "Progress.h"
#include <array>
namespace trees {
struct ChestPool { std::string_view id; float chance; int maxRolls; };
// GameEvents.lootTableLoad applies the probability once per chest pool.
inline constexpr ChestPool chests[]{
    {"simple_dungeon",.05f,10}, {"underwater_ruin_small",.05f,10}, {"underwater_ruin_big",.05f,10},
    {"abandoned_mineshaft",.05f,10}, {"nether_bridge",.05f,10}, {"ruined_portal",.05f,10},
    {"shipwreck_supply",.05f,10}, {"shipwreck_map",.05f,10}, {"bastion_other",.05f,10},
    {"ancient_city",.15f,4}, {"end_city_treasure",.15f,4}, {"bastion_bridge",.15f,4},
    {"bastion_hoglin_stable",.15f,4}, {"desert_pyramid",.15f,4}, {"pillager_outpost",.15f,4},
    {"jungle_temple_dispenser",.15f,4}, {"shipwreck_treasure",.15f,4}, {"stronghold_corridor",.15f,4},
    {"stronghold_crossing",.15f,4}, {"buried_treasure",.75f,1}, {"jungle_temple",.75f,1},
    {"stronghold_library",.75f,1}, {"bastion_treasure",.75f,1}, {"woodland_mansion",.75f,1},
};
constexpr ChestPool const* table(std::string_view id) {
    if (id.starts_with("minecraft:")) id.remove_prefix(10);
    if (id.starts_with("loot_tables/")) id.remove_prefix(12);
    if (!id.starts_with("chests/")) return nullptr;
    id.remove_prefix(7);
    if (id.ends_with(".json")) id.remove_suffix(5);
    // Bedrock table identifiers for the same structure chest types.
    if (id=="monster_room") id="simple_dungeon";
    if (id=="shipwreck") id="shipwreck_map";
    if (id=="shipwrecksupply") id="shipwreck_supply";
    if (id=="shipwrecktreasure") id="shipwreck_treasure";
    if (id=="buriedtreasure") id="buried_treasure";
    if (id=="dispenser_trap") id="jungle_temple_dispenser";
    for (auto const& row: chests) if (id==row.id) return &row;
    return nullptr;
}
}
