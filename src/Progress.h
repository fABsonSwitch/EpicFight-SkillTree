#pragma once
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>

namespace trees {
struct Page { const char *name, *tip; bool locked; unsigned color; };
struct Node {
    const char *skill, *tip;
    int page, x, y, cost;
    uint32_t parents;
    int origin;
    bool dragon;
};
}
#include "graph.h"

namespace trees {
constexpr int count = int(std::size(nodes));
static_assert(count < 32);
constexpr uint32_t bit(int id) { return 1u << id; }
constexpr int limit = std::numeric_limits<int>::max();
constexpr int64_t nextLevelXp(int64_t level) {
    return level < 15 ? 7+level*2 : level < 30 ? 37+(level-15)*5 : 112+(level-30)*9;
}
constexpr int64_t baseXp(int64_t level) {
    if (level <= 16) return level*(level+6);
    if (level <= 31) return (5*level*level-81*level+720)/2;
    return (9*level*level-325*level+4440)/2;
}

enum class Status { Locked, Available, Owned };
struct Progress {
    int points = 0, price = 7, priceLevel = 0;
    bool nether = false, dragon = false;
    uint32_t unlocked = 0;
    // Existing books grant access, never a claim on spent ability points.
    uint32_t inherited = 0;
    // The operator can close a tree or lock a skill without unequipping it.
    bool battlebornLocked = false;
    uint32_t retained = 0;
    uint32_t known() const { return unlocked | inherited; }
    void inherit(int index) {
        if (index<0 || index>=count) return;
        auto mask=bit(nodes[index].origin);
        if (!((unlocked|retained) & mask)) inherited|=mask;
    }
    bool operator==(Progress const&) const = default;

    bool convert(int64_t totalXp) {
        int inc = priceLevel < 15 ? 2 : priceLevel < 30 ? 4 : 6;
        if (totalXp < price || points == limit || price > limit-inc) return false;
        ++points;
        price += inc;
        while (price > nextLevelXp(priceLevel)) ++priceLevel;
        return true;
    }
    bool stone() {
        if (points == limit) return false;
        ++points;
        return true;
    }
    bool visible(int page) const { return page==0 ? !battlebornLocked : page==1 && nether; }
    Status state(int index) const {
        if (index < 0 || index >= count || !visible(nodes[index].page)) return Status::Locked;
        auto id = nodes[index].origin;
        Node const& n = nodes[id];
        auto known=unlocked|inherited;
        if (known & bit(id)) return Status::Owned;
        if ((n.parents & known) != n.parents || (n.dragon && !dragon)) return Status::Locked;
        return Status::Available;
    }
    bool learn(int index) {
        if (state(index) != Status::Available || nodes[index].origin != index || points < nodes[index].cost)
            return false;
        points -= nodes[index].cost;
        retained &= ~bit(index);
        unlocked |= bit(index);
        return true;
    }
    int refund() {
        int total = 0;
        for (int i=0; i<count; ++i)
            if (nodes[i].origin == i && (unlocked & bit(i))) total += nodes[i].cost;
        unlocked = 0;
        points = std::min(points,limit-total)+total;
        return total;
    }
    std::string encode() const {
        auto tag = std::string("epicskills.v1.") + std::to_string(points) + "." + std::to_string(price)
            + "." + std::to_string(priceLevel) + "." + std::to_string(nether)
            + "." + std::to_string(dragon) + "." + std::to_string(unlocked);
        if (inherited || retained || battlebornLocked) tag+="."+std::to_string(inherited);
        if (retained || battlebornLocked)
            tag+="."+std::to_string(retained)+"."+std::to_string(battlebornLocked);
        return tag;
    }
    bool decode(std::string const& tag) {
        if (!tag.starts_with("epicskills.v1.")) return false;
        Progress t;
        std::string data = tag.substr(14);
        std::replace(data.begin(),data.end(),'.',' ');
        std::istringstream in(data);
        if (!(in >> t.points >> t.price >> t.priceLevel >> t.nether >> t.dragon >> t.unlocked)) return false;
        if (!in.eof() && !(in>>t.inherited)) return false;
        if (!in.eof() && !(in>>t.retained>>t.battlebornLocked)) return false;
        if ((t.retained & t.known()) || t.retained >= bit(count)) return false;
        if (t.priceLevel < 0 || t.price < 7 || t.points < 0 || t.price > nextLevelXp(t.priceLevel)
            || (t.unlocked & t.inherited) || (t.unlocked|t.inherited) >= bit(count) || t.encode() != tag) return false;
        for (int i=0;i<count;++i) {
            if (((t.inherited|t.retained) & bit(i)) && nodes[i].origin!=i) return false;
            if (!(t.unlocked & bit(i))) continue;
            auto const& n = nodes[i];
            // A forced grant can bypass a kill check, but must include its parents.
            if (n.origin != i || (n.parents & (t.unlocked|t.inherited)) != n.parents) return false;
        }
        *this = t;
        return true;
    }
};
inline bool awardsStone(std::string_view type, bool playerKill, bool mobLoot, float chance) {
    if (type=="minecraft:evocation_illager") type="minecraft:evoker";
    if (type=="minecraft:zombie_pigman") type="minecraft:zombified_piglin";
    return playerKill && mobLoot && chance < stoneChance
        && std::find(std::begin(stoneSources),std::end(stoneSources),type) != std::end(stoneSources);
}
} // namespace trees
