constexpr std::string_view stoneId = "epicskills:ability_stone";

static bool mobLootEnabled(::GameRules const& rules) {
    for (auto const& entry : *rules.mGameRules) {
        auto const& name=*entry.mName;
        if (name!="domobloot" && name!="doMobLoot" && name!="minecraft:do_mob_loot" && name!="do_mob_loot") continue;
        if (auto enabled=std::get_if<bool>(&*entry.mValue)) return *enabled;
    }
    return false;
}

static bool makeStone(ItemStack& item,int quantity) {
    item.reinit(stoneId,quantity,0);
    return !item.isNull() && item.getTypeName()==stoneId;
}

static void useStone(ServerPlayer& player) {
    auto const& stack=player.getCarriedItem();
    if (stack.isNull() || stack.getTypeName()!=stoneId || !player.isAlive() || player.isSpectator()) return;
    auto save=loadPlayer(player);
    if (!save || !save->p.stone() || !replaceTag(player,save->tag,save->p.encode())) return;
    if (!player.isCreative()) {
        ItemStack rest(stack);
        rest.remove(1);
        player.setSelectedItem(rest);
        player.sendInventory(true);
    }
    screen::gained=true;
    player.sendMessage("Ability points  "+std::to_string(save->p.points));
    log().info("Ability Stone used, now {} AP",save->p.points);
}

static void dropStone(Actor& victim) {
    auto& level=victim.getLevel();
    if (!awardsStone(victim.getTypeName(),true,true,0) || !mobLootEnabled(level.getGameRules())) return;
    if (level.getRandom().nextFloat()>=stoneChance) return;
    ItemStack stone;
    if (makeStone(stone,1) && victim.spawnAtLocation(stone,.25f))
        log().info("Ability Stone dropped by {}",victim.getTypeName());
}

LL_TYPE_INSTANCE_HOOK(StoneChest,ll::memory::HookPriority::Normal,LootTable,&LootTable::fill,void,
                      ::Container& inventory, ::Random& random, ::LootTableContext& context) {
    origin(inventory,random,context);
    if (!api || !api->providerActive()) return;
    auto const* pool=table(*mDir);
    if (!pool) return;
    auto size=inventory.getContainerSize();
    if (size<=0 || size>256 || random.nextFloat()>=pool->chance) return;
    int quantity=pool->maxRolls==1 ? 1 : 1+random.nextInt(pool->maxRolls);
    ItemStack stone;
    if (!makeStone(stone,quantity)) return;
    std::array<int,256> empty{};
    int free=0;
    for (int i=0;i<size;++i) if (inventory.getItem(i).isNull()) empty[free++]=i;
    if (!free) return;
    int slot=empty[random.nextInt(free)];
    if (inventory.getItem(slot).isNull()) {
        inventory.setItem(slot,stone);
        log().info("Added {} Ability Stones to {}",quantity,pool->id);
    }
}
