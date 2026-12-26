namespace commands {
struct Targets { CommandSelector<Player> targets; };
struct Amount { CommandSelector<Player> targets; int value; };
struct Reset { CommandSelector<Player> targets; bool return_points=false; };
struct Branch { CommandSelector<Player> targets; CommandRawText skilltree; };
static ll::event::ListenerPtr registration;

static bool modify(Player& target,Change change) {
    if (!api || !api->providerActive() || target.isClientSide()) return false;
    auto& player=static_cast<ServerPlayer&>(target);
    auto save=loadSkills(player);
    if (!save) return false;
    auto old=save->p;
    auto next=old;
    if (!apply(next,change)) return false;
    auto remove=old.known() & ~next.known();
    if (!clearSlots(change))
        for (int i=0;i<count;++i) if ((remove&bit(i)) && api->equipped(&player,nodes[i].skill))
            next.retained|=bit(i);
    auto tag=next.encode();
    if (!replaceTag(player,save->tag,tag)) return false;
    uint32_t added=0,removed=0;
    auto rollback=[&] {
        for (int i=0;i<count;++i) {
            if (added&bit(i)) api->revokeSkill(&player,nodes[i].skill);
            if (removed&bit(i)) api->grantSkill(&player,nodes[i].skill,0);
        }
        replaceTag(player,tag,save->tag);
        log().warn("Skill tree command interrupted while updating Epic Fight");
        return false;
    };
    for (int i=0;i<count;++i) {
        auto key=nodes[i].skill;
        if ((next.known()&~old.known()&bit(i)) && !api->hasSkill(&player,key)) {
            if (!api->grantSkill(&player,key,0)) return rollback();
            added|=bit(i);
        }
        if ((remove & ~next.retained & bit(i)) && api->hasSkill(&player,key)) {
            if (!api->revokeSkill(&player,key)) return rollback();
            removed|=bit(i);
        }
    }
    if (change.action==Action::Unlock && change.node<0 && !old.visible(change.page))
        screen::notify(player,change.page);
    return true;
}
static void report(CommandOutput& out,unsigned n) {
    if (!n) return out.error("No eligible players matched. Check skill prerequisites and available points.");
    out.success("Updated "+std::to_string(n)+(n==1?" player.":" players."));
}
template<class Args>
void run(CommandOrigin const& origin,CommandOutput& out,Args const& args,Change change) {
    unsigned n=0;
    for (auto* target:args.targets.results(origin)) if (target && modify(*target,change)) ++n;
    report(out,n);
}
static void install() {
    auto& registrar=ll::command::CommandRegistrar::getServerInstance();
    auto& points=registrar.getOrCreateCommand("abilitypoints","Manage ability points",CommandPermissionLevel::GameDirectors);
    points.overload<Targets>().text("get").required("targets").execute(
        [](CommandOrigin const& origin,CommandOutput& out,Targets const& args) {
            Player* found=nullptr;
            for (auto* p:args.targets.results(origin)) {
                if (found) return out.error("Specify one player.");
                found=p;
            }
            if (!found) return out.error("Player not found.");
            auto save=loadPlayer(*found);
            if (!save) return out.error("Cannot read skill tree data.");
            out.success("Ability points: "+std::to_string(save->p.points));
        });
    auto update=[](Action action) {
        return [action](CommandOrigin const& origin,CommandOutput& out,Amount const& args) {
            if (action==Action::Set && args.value<0) return out.error("Ability points cannot be negative.");
            run(origin,out,args,{action,args.value});
        };
    };
    points.overload<Amount>().text("set").required("targets").required("value").execute(update(Action::Set));
    points.overload<Amount>().text("add").required("targets").required("value").execute(update(Action::Add));
    points.overload<Targets>().text("reset_exp_require").required("targets").execute(
        [](CommandOrigin const& origin,CommandOutput& out,Targets const& args) {
            run(origin,out,args,{Action::ResetPrice});
        });

    auto& tree=registrar.getOrCreateCommand("skilltree","Manage Epic Fight skill trees",CommandPermissionLevel::GameDirectors);
    tree.overload().text("reset").execute([](CommandOrigin const& origin,CommandOutput& out) {
        auto* actor=origin.getEntity();
        if (!actor || !actor->isPlayer()) return out.error("Specify a player.");
        report(out,modify(static_cast<Player&>(*actor),{Action::Reset}));
    });
    tree.overload<Reset>().text("reset").required("targets").optional("return_points").execute(
        [](CommandOrigin const& origin,CommandOutput& out,Reset const& args) {
            run(origin,out,args,{Action::Reset,int(args.return_points)});
        });
    auto branch=[](Action action) {
        return [action](CommandOrigin const& origin,CommandOutput& out,Branch const& args) {
            auto change=parse(action,std::string(args.skilltree.mText));
            if (!change) return out.error("Expected tree [skill] [force] and optional [unequip] for lock.");
            run(origin,out,args,*change);
        };
    };
    tree.overload<Branch>().text("unlock").required("targets").required("skilltree").execute(branch(Action::Unlock));
    tree.overload<Branch>().text("lock").required("targets").required("skilltree").execute(branch(Action::Lock));
    log().info("Registered /abilitypoints and /skilltree");
}
static void subscribe() {
    registration=ll::event::EventBus::getInstance().emplaceListener<ll::event::ServerCommandRegisterEvent>(
        [](ll::event::ServerCommandRegisterEvent&) { install(); });
}
static void unsubscribe() {
    if (registration && ll::event::EventBus::getInstance().removeListener(registration)) registration.reset();
}
} // namespace commands
