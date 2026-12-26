#include "Loot.h"
#include "TreeLayout.h"
#include "Operator.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace trees;

int main() {
    static_assert(count==24 && std::size(chests)==24 && std::size(stoneSources)==21);
    for (int i=0; i<10000; ++i) assert(baseXp(i+1)-baseXp(i)==nextLevelXp(i));
    Progress p;
    auto blank=p;
    assert(!p.convert(6) && p==blank);
    for (int i=0;i<15;++i) {
        assert(p.price==7+i*2 && p.priceLevel==i);
        assert(p.convert(p.price));
    }
    assert(p.price==37 && p.priceLevel==15);
    assert(p.convert(37) && p.price==41 && p.priceLevel==16);
    while (p.priceLevel<30) {
        int before=p.price;
        assert(p.convert(before) && p.price==before+4);
    }
    int before=p.price;
    assert(p.convert(before) && p.price==before+6);
    assert(p.stone() && p.price==before+6);
    Progress q;
    assert(q.decode(p.encode()) && p==q);
    assert(!q.decode("epicskills.v1.1.7.0.0.0.2") && p==q);
    assert(!q.decode("epicskills.v1.1.7.0.0.0.0.extra") && p==q);
    for (int i=0;i<count;++i) {
        Progress s;
        s.points=100;
        auto const& n=nodes[i];
        assert(n.origin<=i && n.parents<bit(i));
        if (n.page) assert(!s.learn(i));
        s.nether=true;
        if (n.origin!=i) {assert(!s.learn(i));continue;}
        s.dragon=true;
        for (int j=0;j<i;++j) if (n.parents&bit(j)) {
            s.unlocked=n.parents ^ bit(j);
            assert(!s.learn(i));
        }
        s.unlocked=n.parents;
        s.points=n.cost-1;
        assert(!s.learn(i));
        ++s.points;
        assert(s.learn(i) && s.points==0);
        assert(!s.learn(i) && s.points==0);
    }
    p.points=500;
    int spend=0;
    p.nether=true;
    for (int i=0;i<count;++i) {
        if (nodes[i].origin!=i) {
            assert(p.state(i)==Status::Owned && !p.learn(i));
            continue;
        }
        if (nodes[i].dragon) {
            assert(!p.learn(i));
            p.dragon=true;
        }
        assert(p.learn(i));
        spend+=nodes[i].cost;
        assert(q.decode(p.encode()) && p==q);
    }
    assert(p.refund()==spend && p.points==500 && p.unlocked==0 && p.nether && p.dragon);
    assert(p.refund()==0);
    for (auto id:stoneSources) {
        assert(awardsStone(id,true,true,.01499f));
        assert(!awardsStone(id,true,true,.015f));
        assert(!awardsStone(id,false,true,0));
        assert(!awardsStone(id,true,false,0));
    }
    assert(!awardsStone("minecraft:cow",true,true,0));
    for (auto id:{"minecraft:evocation_illager","minecraft:zombie_pigman"}) {
        assert(awardsStone(id,true,true,.01499f));
        assert(!awardsStone(id,true,true,.015f));
        assert(!awardsStone(id,true,false,0));
        assert(!awardsStone(id,false,true,0));
    }
    assert(!awardsStone("addon:evocation_illager",true,true,0));
    assert(table("loot_tables/chests/monster_room.json")==table("chests/simple_dungeon"));
    std::set<std::string_view> ids;
    for (auto const& c:chests) {
        assert(ids.insert(c.id).second);
        assert(table("loot_tables/chests/"+std::string(c.id)+".json")==&c);
    }
    assert(table("chests/shipwreck")->chance==.05f);
    assert(table("chests/shipwrecktreasure")->maxRolls==4);
    assert(table("chests/buriedtreasure")->chance==.75f);
    assert(!table("custom:chests/desert_pyramid"));
    Progress migrant;
    migrant.inherit(7);
    migrant.inherit(8);
    migrant.points=3;
    assert(!migrant.learn(8) && migrant.learn(9));
    migrant.inherit(9);
    assert(q.decode(migrant.encode()) && q==migrant);
    assert(q.refund()==3 && q.points==3 && q.state(7)==Status::Owned && q.state(8)==Status::Owned);
    assert(q.state(9)==Status::Available && q.refund()==0);
    using namespace trees::commands;
    Progress operatorTest;
    assert(!apply(operatorTest,{Action::Set,-1}));
    assert(apply(operatorTest,{Action::Set,1}));
    assert(apply(operatorTest,{Action::Add,-12}) && operatorTest.points==0);
    assert(apply(operatorTest,{Action::Add,5}) && operatorTest.points==5);
    assert(apply(operatorTest,{Action::ResetPrice}) && operatorTest.priceLevel==1);
    auto execute=[&](Action op,std::string args) {
        auto cmd=parse(op,args);
        auto prev=operatorTest;
        if (!cmd || !apply(operatorTest,*cmd)) {
            assert(prev==operatorTest);
            return false;
        }
        assert(q.decode(operatorTest.encode()) && q==operatorTest);
        return true;
    };
    assert(!execute(Action::Unlock,"battleborn unknown true"));
    assert(!execute(Action::Unlock,"battleborn true"));
    assert(!execute(Action::Unlock,"unknown"));
    assert(!execute(Action::Lock,"battleborn roll true true wrong"));
    assert(!execute(Action::Unlock,"battleborn phantom_ascent false"));
    assert(execute(Action::Unlock,"epicskills:battleborn epicfight:roll"));
    assert(execute(Action::Unlock,"battleborn phantom_ascent false"));
    assert(operatorTest.points==5 && operatorTest.state(1)==Status::Owned);
    assert(!execute(Action::Lock,"battleborn roll"));
    assert(!execute(Action::Lock,"battleborn"));
    assert(execute(Action::Lock,"battleborn roll true true"));
    assert(operatorTest.state(1)==Status::Locked && operatorTest.state(0)==Status::Available);
    assert(execute(Action::Lock,"battleborn"));
    assert(!operatorTest.visible(0));
    assert(execute(Action::Unlock,"battleborn meteor_slam true"));
    assert(!operatorTest.dragon && !operatorTest.visible(0));
    assert(execute(Action::Unlock,"battleborn"));
    assert(operatorTest.state(18)==Status::Owned && operatorTest.state(13)==Status::Owned);
    assert(execute(Action::Unlock,"epicskills:infernal_might"));
    assert(execute(Action::Unlock,"infernal_might adaptive_skin true"));
    assert(operatorTest.state(23)==Status::Owned);
    assert(!execute(Action::Lock,"infernal_might"));
    assert(execute(Action::Lock,"infernal_might true false"));
    assert(!operatorTest.visible(1) && operatorTest.state(13)==Status::Owned);
    assert(apply(operatorTest,{Action::Reset,1}) && operatorTest.points>5 && !operatorTest.known());
    assert(!operatorTest.dragon && operatorTest.state(18)==Status::Locked);
    assert(clearSlots({Action::Reset,1}) && !clearSlots({Action::Reset}));
    assert(!clearSlots({Action::Lock}) && clearSlots({Action::Lock,0,0,1,true,true}));
    assert(execute(Action::Unlock,"battleborn impact_guard true"));
    assert(execute(Action::Unlock,"battleborn demolition_leap true"));
    assert(operatorTest.state(18)==Status::Locked);
    operatorTest.dragon=true;
    assert(operatorTest.state(18)==Status::Available);
    assert(apply(operatorTest,{Action::Reset}) && operatorTest.dragon);
    operatorTest.retained=bit(0);
    operatorTest.inherit(0);
    assert(q.decode(operatorTest.encode()) && q==operatorTest && !q.known());
    assert(q.learn(0) && !q.retained);
    for (auto dims: {std::array<float,3>{1718,665,1}, {860,360,4}, {640,360,3}, {960,540,2}}) {
        Panel ui;
        ui.resize(dims[0],dims[1],dims[2]);
        assert(ui.guiScale>=2 && ui.fitPixels()>1);
        for (int i=0;i<count;++i) {
            auto const& n=nodes[i];
            ui.page=n.page;
            ui.x=44+n.x*ui.scale(); ui.y=34+n.y*ui.scale();
            assert(ui.hovered()==i);
            assert(ui.x+24*ui.scale()<=ui.width && ui.y+24*ui.scale()<=ui.height);
        }
        auto initial=ui.scale();
        ui.zoomBy(1); assert(ui.scale()>initial);
        ui.zoomBy(-1); assert(ui.scale()<=initial);
    }
    Panel panel;
    panel.zoom=2;
    panel.width=720; panel.height=480; panel.guiScale=2.f;
    panel.progress=q;panel.progress.nether=true;
    for (auto const& edge:edges) {
        assert(edge.x1==edge.x2 || edge.y1==edge.y2);
        assert(edge.parent>=0 && edge.parent<count);
    }
    for (int i=0;i<count;++i) {
        panel.page=nodes[i].page;
        panel.x=44.f+nodes[i].x;
        panel.y=34.f+nodes[i].y;
        assert(panel.hovered()==i);
        assert(!key(i).empty() && key(i)[0]!=':');
    }
    assert(key(0)=="roll");
    panel.zoomBy(1);assert(panel.scale()==1.5f);
    panel.focus(22);assert(panel.page==0 && panel.detail==-1);
    panel.x=360;panel.y=240;assert(panel.hovered()==13);
    panel.dragging=true;panel.move(-10,-10);assert(panel.hovered()==13);
    panel.focus(13);assert(!panel.dragging && panel.detail==13);
    panel.x=420;panel.y=333;assert(panel.overAction());
    panel.selecting=true;
    for (int j=0;j<3;++j) {
        panel.x=360.f-60+60*j;
        panel.y=220.f;
        assert(panel.slotAt()==j+1);
        assert(panel.canChoose(j+1) && !panel.canChoose(0) && !panel.canChoose(4));
        panel.wait[j]=10;
        assert(!panel.canChoose(j+1));
        panel.wait[j]=0;
    }
    panel.back();assert(panel.detail==13 && !panel.selecting);
    panel.back();assert(panel.detail==-1);
    std::cout << "All 24 nodes, " << spend << " AP, 24 pools, 21 mobs, tiered XP, persistence and command transitions passed\n";
}
