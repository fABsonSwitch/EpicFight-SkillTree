#pragma once
#include "Progress.h"
#include <optional>

namespace trees::commands {
enum class Action { Add, Set, ResetPrice, Reset, Unlock, Lock };
struct Change {
    Action action;
    int value=0;
    int page=-1, node=-1;
    bool force=false, unequip=false;
};
// The refund command calls deallocateAbilityPoints(true) in Java.
// A normal administrative lock has its own independent unequip flag.
constexpr bool clearSlots(Change cmd) {
    return cmd.unequip || (cmd.action==Action::Reset && cmd.value!=0);
}
inline std::optional<Change> parse(Action action,std::string const& args) {
    Change cmd{action};
    std::istringstream stream(args);
    std::string arg;
    if (!(stream>>arg)) return {};
    if (arg=="epicskills:battleborn" || arg=="battleborn") cmd.page=0;
    else if (arg=="epicskills:infernal_might" || arg=="infernal_might") cmd.page=1;
    else return {};
    if (!(stream>>arg)) return cmd;
    if (arg!="true" && arg!="false") {
        if (arg.find(':')==std::string::npos) arg="epicfight:"+arg;
        for (int i=0;i<count;++i) if (nodes[i].page==cmd.page && arg==nodes[i].skill) cmd.node=i;
        if (cmd.node<0) return {};
        if (!(stream>>arg)) return cmd;
    } else if (action!=Action::Lock) return {};
    if (arg!="true" && arg!="false") return {};
    cmd.force=arg=="true";
    if (!(stream>>arg)) return cmd;
    if (action!=Action::Lock || (arg!="true" && arg!="false")) return {};
    cmd.unequip=arg=="true";
    if (stream>>arg) return {};
    return cmd;
}
// The exported graph is topologically sorted. A forced unlock walks towards
// the roots. A forced lock walks towards leaves, including cross-page links.
constexpr uint32_t ancestors(int i) {
    uint32_t mask=bit(i);
    for (int j=i;j>=0;--j) if (mask&bit(j)) mask|=nodes[j].parents;
    return mask;
}
constexpr uint32_t descendants(uint32_t mask) {
    for (int i=0;i<count;++i) if (nodes[i].parents&mask) mask|=bit(i);
    return mask;
}
inline bool apply(Progress& p,Change cmd) {
    const auto known=p.known();
    switch(cmd.action) {
    case Action::Set:
        if (cmd.value<0) return false;
        p.points=cmd.value;
        return true;
    case Action::Add:
        p.points=int(std::clamp<int64_t>(int64_t(p.points)+cmd.value,0,limit));
        return true;
    case Action::ResetPrice:
        p.price=7;
        p.priceLevel=1;
        return true;
    case Action::Reset:
        if (cmd.value) p.refund();
        else {
            p.unlocked=0;
            p.nether=false;
            p.battlebornLocked=false;
            // Kill statistics survive tree resets.
        }
        return true;
    default: break;
    }
    if (cmd.page<0 || cmd.page>1 || cmd.node< -1 || cmd.node>=count) return false;
    if (cmd.node>=0 && nodes[cmd.node].page!=cmd.page) return false;
    if (cmd.node<0) {
        bool unlock=cmd.action==Action::Unlock;
        if (!unlock) {
            uint32_t roots=0;
            for (int i=0;i<count;++i) if (nodes[i].page==cmd.page && !nodes[i].parents)
                roots|=bit(nodes[i].origin);
            if (!cmd.force && (roots&known)) return false;
            // ImportedNode.setNodeState is a no-op in the source.
            for (int i=0;i<count;++i) if (nodes[i].page==cmd.page && nodes[i].origin!=i)
                roots&=~bit(nodes[i].origin);
            auto removed=descendants(roots);
            p.unlocked&=~removed;
            p.inherited&=~removed;
        }
        if (!cmd.page) p.battlebornLocked=!unlock;
        else p.nether=unlock;
        return true;
    }
    auto i=cmd.node;
    auto state=p.state(i);
    if (!cmd.force && state==Status::Locked) return false;
    if (cmd.action==Action::Unlock) {
        if (!cmd.force && state!=Status::Owned && nodes[i].cost>p.points) return false;
        if (nodes[i].origin!=i) return true;
        // PlayerSkillTreeCommand uses canUnlockNode with spend=false.
        auto add=ancestors(i);
        p.unlocked|=add & ~p.inherited;
        p.retained&=~add;
    } else {
        if (nodes[i].origin!=i) return true;
        auto removed=descendants(bit(i));
        if (!cmd.force && (removed & known & ~bit(i))) return false;
        p.unlocked&=~removed;
        p.inherited&=~removed;
    }
    return true;
}
} // namespace trees::commands
