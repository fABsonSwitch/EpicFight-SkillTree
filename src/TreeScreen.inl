// Client events only read a copied snapshot. Skill mutation goes through the
// host tick, which rechecks cost, dependencies and XP for every request.
namespace screen {
static std::atomic<bool> open{}, requested{}, gained{}, hoverSound{};
static ll::event::ListenerPtr keys,mouse,hud;
struct Description { std::string body; std::vector<std::string> stats; };
static std::array<Description,count> descriptions;
static std::mutex lock;
static Panel panel;
struct Notice { int page; uint64_t actor; uint64_t until; };
static Notice notice{};
static std::atomic<bool> notifying{};
static void notify(ServerPlayer& player,int page) {
    if (!player.hasRuntimeID()) return;
    std::lock_guard guard(lock);
    notice={page,uint64_t(player.getRuntimeID().rawID),GetTickCount64()+5000};
    notifying=true;
}
enum class Action { None, Convert, Learn, Editor, Change };
struct Request { Action action{}; int value=-1, slot=0; };
static Request pending;

static void close() {
    open=false;
    if (api) api->setTreeOpen(0);
}
static void snapshot(ServerPlayer& player,bool start) {
    auto save=loadSkills(player,start);
    if (!save) { close(); return; }
    auto balance=xp(player);
    uint32_t equipped=0;
    for (int i=0;i<count;++i) {
        if (nodes[i].origin==i && save->p.state(i)==Status::Owned && api->equipped(&player,nodes[i].skill))
            equipped|=bit(i);
    }
    std::array<int,3> passives{-1,-1,-1},wait{};
    for (int j=0;j<3;++j) {
        char const* skill=nullptr;
        wait[j]=api->passiveSlot(&player,j+1,&skill);
        if (skill) for (int i=0;i<count;++i)
            if (nodes[i].origin==i && key(i)==skill) passives[j]=i;
    }
    std::lock_guard guard(lock);
    if (start) {
        panel={}; pending={};
        open=true;
        api->setTreeOpen(1);
    }
    panel.progress=save->p;
    if (!panel.progress.visible(panel.page)) {
        if (!panel.progress.visible(1-panel.page)) { close(); return; }
        panel.page=1-panel.page;
        panel.detail=-1;
        panel.selecting=false;
    }
    panel.experience=balance;
    panel.equipped=equipped;
    panel.passives=passives;
    panel.wait=wait;
}
static void onHost(ServerPlayer& player) {
    if ((open && !api->treeRequested()) || !api->acceptsInput() || !player.isAlive() || player.isSpectator()) {
        requested=false;
        if (open) close();
        return;
    }
    if (requested.exchange(false) && !open) {
        snapshot(player,true);
        log().info("Opening skill tree");
    }
    if (!open) return;
    Request task;
    {
        std::lock_guard guard(lock);
        task=pending;
        pending={};
        if (panel.cooldown>0) --panel.cooldown;
        if (panel.blocked>0) --panel.blocked;
        for (auto& ticks:panel.wait) if (ticks>0) --ticks;
    }
    if (task.action==Action::Change && task.value>=0 && task.value<count) {
        auto result=api->changeSlot(&player,nodes[task.value].skill,task.slot);
        std::lock_guard guard(lock);
        panel.selecting=false;
        if (result==1) panel.back();
        else if (result<0) panel.cooldown=-result;
        else panel.blocked=40;
    }
    if (task.action==Action::Editor) {
        close();
        api->openEditor();
        return;
    }
    if (task.action==Action::Convert && convert(player,task.value)) gained=true;
    if (task.action==Action::Learn && learn(player,task.value)) {
        std::lock_guard guard(lock);
        panel.detail=-1;
    }
    static unsigned age=0;
    if (task.action!=Action::None || ++age%10==0) snapshot(player,false);
}
static void keyEvent(ll::event::KeyInputEvent& e) {
    if (!api || !api->providerActive()) return;
    int k=e.keyCode();
    if (!open) {
        if (k=='N' && e.isDown() && api->acceptsInput()) {requested=true;e.cancel();}
        return;
    }
    e.cancel();
    if (!e.isDown()) return;
    std::lock_guard guard(lock);
    if (k==VK_ESCAPE || k=='N') {
        if (panel.detail>=0) panel.back();
        else close();
    } else if (panel.selecting && k>='1' && k<='3') {
        if (panel.canChoose(k-'0')) pending={Action::Change,panel.detail,k-'0'};
    } else if (k=='K') pending={Action::Editor};
    else if (k==VK_TAB && panel.progress.visible(1-panel.page) && panel.detail<0) panel.page=1-panel.page;
}
static void hoverAt(Panel& s,float x,float y) {
    int previous=s.hovered();
    s.move(x-s.x,y-s.y);
    if (s.hovered()>=0 && s.hovered()!=previous) hoverSound=true;
}
static void pointer(ll::event::MouseInputEvent& e) {
    if (!open) return;
    int button=e.actionButtonId(), data=e.buttonData();
    // Bedrock records the position of movement events in its screen view.
    // Cancelling a move leaves the next click at the previous screen's coordinates.
    if (button==0 || button==7) return;
    e.cancel();
    std::lock_guard guard(lock);
    auto& s=panel;
    if (!s.width || !s.height || !api->treeScreen()) return;
    if (button==1 || button==2) hoverAt(s,e.x()/s.guiScale,e.y()/s.guiScale);
    if (button==1 && !data) s.dragging=false;
    else if (s.detail>=0) {
        if (button==2 && data) s.back();
        else if (button==1 && data && s.selecting) {
            if (auto slot=s.slotAt();s.canChoose(slot)) pending={Action::Change,s.detail,slot};
        }
        else if (button==1 && data && s.overAction()) {
            auto state=s.progress.state(s.detail);
            if (state==Status::Owned) {
                if (s.equipped & bit(s.detail)) pending={Action::Change,s.detail,-1};
                else if (std::string_view(category(key(s.detail)).key)=="passive") s.selecting=true;
                else pending={Action::Change,s.detail,0};
            }
            else if (state==Status::Available && nodes[s.detail].cost<=s.progress.points)
                pending={Action::Learn,s.detail};
        }
    } else if (button==4 && data) s.zoomBy(data>0?1:-1);
    else if (button==1 && data) {
        for (int i=0;i<2;++i) if (s.over(4,10+i*36,32,32)) {
            if (s.progress.visible(i)) s.page=i;
            return;
        }
        if (s.over(s.width-30,8,20,20)) pending={Action::Editor};
        else if (s.over(s.width-106,9,16,16)) pending={Action::Convert,s.progress.price};
        else if (s.over(s.buttonX(),16,12,12)) s.zoomBy(1);
        else if (s.over(s.buttonX()+13,16,12,12)) s.zoomBy(-1);
        else if (int id=s.hovered();id>=0) s.focus(id);
        else if (s.x>44 && s.y>34) s.dragging=true;
    }
}

static void render(::UIRenderContext& ui,Panel const& s,bool show,int toast) {
    static const ::HashedString material("ui_textured_and_glcolor");
    auto color=[](unsigned rgb){return ::mce::Color(((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,1.f);};
    const float scale=s.drawScale;
    auto fill=[&](float x,float y,float w,float h,unsigned c,float a=1.f) {
        if (w<=0 || h<=0) return;
        ::RectangleArea rect{x*scale,(x+w)*scale,y*scale,(y+h)*scale};
        ui.fillRectangle(rect,color(c),a);
    };
    auto image=[&](std::string path,float x,float y,float w,float h,unsigned tint=0xffffff,float a=1.f,
                   bool crop=false,float vsize=1.f,float u0=0,float v0=0,float usize=1.f) {
        float u=0,v=0;
        if (crop) {
            if (x+w<=44 || y+h<=34 || x>=s.width || y>=s.height) return;
            if (x<44) {u=(44-x)/w;w-=44-x;x=44;}
            if (y<34) {v=(34-y)/h;h-=34-y;y=34;}
        }
        path="textures/"+path;
        auto tex=ui.getTexture(::ResourceLocation{::Core::PathView(path)},false);
        auto* d=tex.mClientTexture.get();
        if (!d || d->mIsMissingTexture==::IsMissingTexture::Yes ||
            !(unsigned(d->mTextureLoadState)&unsigned(::TextureLoadState::LoadedBit))) return;
        ui.drawImage(*d->mClientTexture,{x*scale,y*scale},{w*scale,h*scale},{u0+u*usize,v0+v*vsize},{(1-u)*usize,(1-v)*vsize},false);
        ui.flushImages(color(tint),a,material);
    };
    auto text=[&](float x,float y,float w,std::string label,unsigned tint=0xffffff,bool center=false,float z=1.f){
        ::RectangleArea rect{x*scale,(x+w)*scale,(y-1)*scale,(y+11)*scale};
        auto align=center?::ui::TextAlignment::Center : ::ui::TextAlignment::Left;
        ui.drawDebugText(rect,std::move(label),color(tint),1.f,align,
            ::TextMeasureData{z*scale,0.f,false,false,false,align},::CaretMeasureData{-1,false});
    };
    auto button=[&](float x,float y,float w,float h,bool enabled) {
        bool focus=enabled && s.over(x,y,w,h);
        fill(x,y,w,h,focus?0xffffff:0);
        fill(x+1,y+1,w-2,h-2,enabled?(focus?0x939393:0x717171):0x323232);
    };
    auto width=s.width,height=s.height;
    static constexpr char const* pageKey[]{"battleborn","infernal_might"};
    std::string root="epicskills/";
    auto notification=[&] {
        if (toast<0) return;
        auto x=width-160;
        fill(x,0,160,32,0x141414);
        fill(x+1,1,158,30,0x555555);
        fill(x+2,2,156,28,0x242424);
        image(root+"skill_tree/icon/"+pageKey[toast],x+3,-1,32,32);
        text(x+36,6,124,"New skill tree unlocked",0xffffff,false,.9f);
        text(x+36,17,124,"["+std::string(pages[toast].name)+"]",pages[toast].color);
        ui.flushText(0.f,std::nullopt);
    };
    if (!show) { notification(); return; }
    fill(0,0,width,height,0x0e0906);
    image(root+"skill_tree/background/"+pageKey[s.page],0,0,width,height);
    fill(0,0,39,height,pages[s.page].color,200/255.f);
    fill(44,32,width-54,2,pages[s.page].color,200/255.f);
    text(46,18,100,pages[s.page].name);
    std::string tip, note;
    for (int i=0;i<2;++i) {
        float y=10.f+36*i;
        bool enabled=s.progress.visible(i), hover=s.over(4,y,32,32);
        auto style=!enabled?"_disabled":hover?"_highlighted":"";
        image(root+"sprites/widget/skill_tree_button"+style,4,y,32,32);
        image(root+"skill_tree/icon/"+pageKey[i],4,y,32,32,enabled?0xffffff:0x4c4c4c);
        if (hover) {tip=pages[i].name;if (!enabled) note=pages[i].tip;}
    }
    auto plus=s.buttonX();
    button(plus,16,12,12,true);button(plus+13,16,12,12,true);
    text(plus,18,12,"+",0xffffff,true);text(plus+13,18,12,"-",0xffffff,true);
    button(width-30,8,20,20,true);
    image("items/epicfight/skillbook_passive",width-28,10,16,16);
    image(root+"widget/ability_points",width-166,10,16,16);
    text(width-142,14,36,std::to_string(s.progress.points));
    text(width-86,14,55,std::to_string(s.experience)+" / "+std::to_string(s.progress.price));
    bool affordable=s.experience>=s.progress.price;
    image("items/experience_bottle",width-106,9,16,16,affordable?0x9eff72:0x707070);
    if (s.over(width-106,9,16,16)) tip="Convert "+std::to_string(s.progress.price)+" XP to 1 AP";
    else if (s.over(width-30,8,20,20)) tip="Open skill editor";
    else if (s.over(width-166,10,40,16)) tip="Ability points";
    else if (s.over(width-86,14,55,10)) tip="Have / needed experience to convert to ability points";

    float z=s.scale();
    auto origin=s.views[s.page];
    for (auto const& link:edges) {
        if (link.page!=s.page) continue;
        float left=std::max(44.f,origin.left+(std::min(link.x1,link.x2)-1)*z);
        float top=std::max(34.f,origin.top+(std::min(link.y1,link.y2)-1)*z);
        float right=origin.left+(std::max(link.x1,link.x2)+1)*z;
        float bottom=origin.top+(std::max(link.y1,link.y2)+1)*z;
        fill(left,top,right-left,bottom-top,s.progress.state(link.parent)==Status::Owned?0xd6d2c5:0);
    }
    auto hover=s.hovered();
    for (int i=0;i<count;++i) {
        auto const& n=nodes[i];
        if (n.page!=s.page) continue;
        auto status=s.progress.state(i);
        bool imported=n.origin!=i;
        float alpha=imported?.4f:1.f;
        bool equipped=(s.equipped & bit(n.origin))!=0;
        auto state=status==Status::Locked?"locked":status==Status::Available?"unlockable":equipped?"equipped":"acquired";
        auto tint=status==Status::Locked?0x575757:status==Status::Available?0x989898:equipped?0xfbfcee:0xe0dace;
        auto cat=category(key(i));
        float x=origin.left+(n.x-16)*z,y=origin.top+(n.y-16)*z;
        image(root+"widget/node/"+cat.key+"/"+state,x-cat.dx*z,y-cat.dy*z,(32+2*cat.dx)*z,(32+2*cat.dy)*z,0xffffff,alpha,true);
        image("epicfight/editor/"+std::string(key(i)),x,y,32*z,32*z,tint,alpha,true);
        if (n.dragon && !s.progress.dragon && status!=Status::Owned) image(root+"widget/locker",x,y,32*z,32*z,0xffffff,1,true);
        if (!imported && status!=Status::Owned && x+25*z>=44 && y+24*z>=34) {
            float a=x+25*z,b=y+24*z;
            fill(a,b,11*z,12*z,0x686868);
            fill(a+z,b+z,9*z,10*z,0);
            text(a,b+2*z,11*z,std::to_string(n.cost),s.progress.points<n.cost?0xff0000:0xffffff,true,z);
        }
        if (hover==i) {
            tip=title(i);
            if (imported) note="This skill is from "+std::string(pages[nodes[n.origin].page].name);
            if (n.dragon && !s.progress.dragon && status!=Status::Owned) note=n.tip;
        }
    }
    ui.flushText(0.f,std::nullopt);
    if (s.detail>=0) {
        auto const& n=nodes[s.detail];
        tip.clear(); note.clear();
        float k=std::min({1.f,width/390.f,height/284.f});
        float cx=width/2,cy=height/2;
        fill(0,0,width,height,0,.62f);
        image("epicfight/editor/skillbook",cx-192*k,cy-140*k,384*k,279*k,0xffffff,1,false,186/256.f);
        image("epicfight/editor/"+std::string(key(s.detail)),cx-122*k,cy-99*k,68*k,68*k);
        text(cx-158*k,cy-8*k,144*k,title(s.detail),0,true,k);
        auto cat=std::string(category(key(s.detail)).key);
        cat[0]=char(std::toupper(static_cast<unsigned char>(cat[0])));
        text(cx-158*k,cy+7*k,144*k,"("+cat+")",0,true,k);
        float y=cy-96*k;
        auto const& info=descriptions[s.detail];
        wrap(info.body,148,[&](std::string_view line){
            if (y<cy+75*k && !line.empty()) text(cx+16*k,y,148*k,std::string(line),0,false,k);
            y+=9*k;
        });
        auto symbol=[&](float x,float line,float side,float u,float v,float span){
            image("epicfight/editor/skillbook",cx+x*k,cy+line*k,side*k,side*k,0xffffff,1,false,
                  10/256.f,u/256.f,v/256.f,span/256.f);
        };
        float emblem=cat=="Dodge"?115:cat=="Guard"?124:cat=="Identity"?133:cat=="Mover"?142:151;
        symbol(-160,-73,12,emblem,211,9);
        symbol(-28,-73,12,emblem+9,211,-9);
        float line=27;
        int entries=0;
        costs(key(s.detail),[&](int icon,std::string_view label){
            symbol(-158,line-2,13,float(icon),205,10);
            text(cx-142*k,cy+line*k,130*k,std::string(label),0,false,k);
            line+=16;++entries;
        });
        line=27.f+entries*20.f;
        for (auto const& stat:info.stats) {
            bool cost=stat.find('+')==std::string::npos;
            int col=stat.starts_with("Max Health")?22:stat.starts_with("Attack Damage")?52:
                    stat.starts_with("Stamina Regen")?62:stat.starts_with("Attack Speed")?72:cost?32:42;
            symbol(-158,line-2,13,float(col),cost?205:195,10);
            auto split=stat.find("  ");
            auto label=stat.substr(0,split), value=split==std::string::npos?std::string{}:stat.substr(split+2);
            if (cost && value.find('.')==std::string::npos) value+=".0";
            if (!cost && label=="Stamina") label="Max Stamina";
            if (key(s.detail)=="demolition_leap") label="per second";
            text(cx-142*k,cy+line*k,130*k,cost?value+" "+label:label+"  "+value,0,false,k);
            line+=16;
        }
        auto status=s.progress.state(s.detail);
        bool active=(status==Status::Owned && !s.cooldown) || (status==Status::Available && s.progress.points>=n.cost);
        bool equipped=(s.equipped & bit(s.detail))!=0;
        button(cx+54*k,cy+90*k,67*k,21*k,active);
        text(cx+54*k,cy+96*k,67*k,status==Status::Owned?(equipped?"Unequip":"Equip"):status==Status::Locked?"Locked":"Unlock",active?0xffffff:0x999999,true,k);
        ui.flushText(0.f,std::nullopt);
        if (s.selecting) {
            fill(0,0,width,height,0,.62f);
            text(cx-125*k,cy-60*k,250*k,"Choose a slot to replace the skill",0xffffff,true,k);
            for (int j=0;j<3;++j) {
                float left=cx+(-84+60*j)*k;
                int id=s.passives[j];
                bool ready=s.canChoose(j+1);
                button(left,cy-40*k,48*k,48*k,ready);
                if (id>=0)
                    image("epicfight/editor/"+std::string(key(id)),left+8*k,cy-32*k,32*k,32*k,ready?0xffffff:0x777777);
                else text(left,cy-20*k,48*k,"Empty",0xbfbfbf,true,k);
                text(left,cy+14*k,48*k,std::to_string(j+1),0xffffff,true,k);
                if (s.slotAt()==j+1) {
                    tip=id<0?"Empty":title(id);
                    if (s.wait[j]>0) note="You can replace skill "+std::to_string((s.wait[j]+19)/20)+" seconds later";
                }
            }
        } else if (s.cooldown) tip="Slot on cooldown  "+std::to_string((s.cooldown+19)/20)+" s";
        else if (s.blocked) tip="Slot unavailable";
        else if (s.overAction() && !active)
            tip=status==Status::Locked?"The skill is locked":"The skill requires "+std::to_string(n.cost)+" AP. You have "+std::to_string(s.progress.points);
    }
    if (!tip.empty()) {
        float w=6*float(std::max(tip.size(),note.size()))+8;
        float x=std::max(0.f,std::min(s.x+11,width-w-2)),y=std::max(1.f,std::min(s.y-12,height-30));
        fill(x,y,w,note.empty()?16.f:27.f,0x130421,.97f);
        text(x+4,y+4,w,tip);
        if (!note.empty()) text(x+4,y+15,w,note,0xc9c9c9);
    }
    ui.flushText(0.f,std::nullopt);
    notification();
}
static void draw(ll::event::BeforeUIRenderEvent& event) {
    if (!open && !gained && !hoverSound && !notifying) return;
    auto& ui=event.uiRenderContext();
    if (open) {
        UIScene const& current=ui.mCurrentScene;
        if (!api || !api->treeScreen() || static_cast<AbstractScene const*>(&current)!=api->treeScreen()) return;
        event.cancel();
    } else {
        auto name=event.screenView().getScreenName();
        if (name!="hud_screen" && name!="hud.hud_screen") return;
    }
    if (auto* player=ui.mClient.getLocalPlayer();player && (gained || hoverSound)) {
        auto engine=player->getLevel().getSoundPlayer();
        if (gained.exchange(false)) engine->playUI("epicskills.ui.gain_ability_points",1.f,1.f);
        if (hoverSound.exchange(false)) engine->playUI("epicskills.ui.hover",1.f,1.f);
    }
    if (!open && !notifying) return;
    auto gui=ui.mClient.getGuiData();
    if (!gui->mScreenSizeDataValid) return;
    auto size=*gui->mScreenSizeData->clientUIScreenSize;
    if (size.x<100 || size.y<100) return;
    Panel view;
    int toast=-1;
    bool show=false;
    {

        std::lock_guard guard(lock);
        show=open;
        if (notifying) {
            auto* player=ui.mClient.getLocalPlayer();
            if (GetTickCount64()>=notice.until) notifying=false;
            else if (player && player->hasRuntimeID() && uint64_t(player->getRuntimeID().rawID)==notice.actor)
                toast=notice.page;
        }
        if (!show && toast<0) return;
        panel.resize(size.x,size.y,std::max(1.f,1.f/float(gui->mInvGuiScale)));
        if (show) {
            auto pt=event.screenView().mPointerLocationPrevious.get();
            hoverAt(panel,pt.x/panel.drawScale,pt.y/panel.drawScale);
        }
        view=panel;
    }
    render(ui,view,show,toast);
}
static void install() {
    auto file=ll::mod::NativeMod::current()->getModDir().parent_path()/"fABsEpicFight"/"resources"/"skill_pages.txt";
    std::ifstream stream(file);
    std::string row;
    while (std::getline(stream,row)) {
        std::istringstream fields(row);
        std::string id,body;
        if (!std::getline(fields,id,'\t') || !std::getline(fields,body,'\t')) continue;
        for (auto pos=body.find("\\n");pos!=std::string::npos;pos=body.find("\\n",pos+1))
            body.replace(pos,2,"\n");
        Description value{body,{}};
        std::string stat;
        while (std::getline(fields,stat,'\t')) value.stats.push_back(stat);
        for (int i=0;i<count;++i) if (key(i)==id) descriptions[i]=value;
    }
    auto& bus=ll::event::EventBus::getInstance();
    keys=bus.emplaceListener<ll::event::KeyInputEvent>([](ll::event::KeyInputEvent& e){keyEvent(e);});
    mouse=bus.emplaceListener<ll::event::MouseInputEvent>([](ll::event::MouseInputEvent& e){pointer(e);});
    hud=bus.emplaceListener<ll::event::BeforeUIRenderEvent>([](ll::event::BeforeUIRenderEvent& e){draw(e);});
}
static void uninstall() {
    close();
    requested=false;
    notifying=false;
    auto& bus=ll::event::EventBus::getInstance();
    for (auto* listener:{&keys,&mouse,&hud}) if (*listener && bus.removeListener(*listener)) listener->reset();
}
} // namespace screen
