#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/binding/LevelEditorLayer.hpp>
#include <Geode/binding/LevelSettingsObject.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/LevelTools.hpp>
#include <Geode/binding/GameObject.hpp>
#include <array>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

namespace {
constexpr int BLOCK = 1;
constexpr int SPIKE = 8;
constexpr float FALLBACK_BPM = 140.f;
constexpr float FALLBACK_SECONDS = 180.f;

struct BeatPattern { int floor; int ceiling; bool platform; };
constexpr std::array<BeatPattern, 16> PATTERN{{
    {1,0,false},{1,0,false},{0,1,false},{1,0,true},
    {2,0,false},{0,1,false},{1,1,false},{0,0,true},
    {2,0,false},{0,2,false},{1,0,true},{0,1,false},
    {2,1,false},{1,2,false},{0,0,true},{1,1,false}
}};

struct Plan {
    float bpm = FALLBACK_BPM;
    float seconds = FALLBACK_SECONDS;
    float offset = 0.f;
    float startX = 300.f;
    int beats = 420;
    bool existing = false;
};

Plan makePlan(LevelEditorLayer* editor) {
    Plan p;
    if (!editor) return p;
    if (editor->m_levelSettings) {
        p.offset = editor->m_levelSettings->m_songOffset;
        if (editor->m_levelSettings->m_level) {
            int id = editor->m_levelSettings->m_level->m_songID;
            if (id > 0) {
                int bpm = LevelTools::getAudioBPM(id);
                if (bpm > 0) p.bpm = static_cast<float>(bpm);
            }
        }
    }
    if (editor->m_objects && editor->m_objects->count() > 0) {
        p.startX = std::max(300.f, editor->getLastObjectX() + 180.f);
        p.existing = true;
    }
    p.beats = std::clamp(static_cast<int>(std::ceil(p.seconds * p.bpm / 60.f)), 64, 1200);
    return p;
}

void place(LevelEditorLayer* editor, int id, float x, float y, float rotation = 0.f) {
    auto object = editor->createObject(id, {x,y}, false);
    if (object) object->setRotation(rotation);
}

void placeRun(LevelEditorLayer* editor, int id, float x, float y, int count, float step, bool ceiling) {
    for (int i = 0; i < count; ++i)
        place(editor, id, x + step * i, y, ceiling ? 180.f : 0.f);
}

void generateBeat(LevelEditorLayer* editor, Plan const& p, int index) {
    auto const& pattern = PATTERN[static_cast<size_t>(index) % PATTERN.size()];
    float seconds = index * 60.f / p.bpm;
    auto mapped = editor->posForTime(seconds + p.offset, 0, 0, false, 0);
    float x = mapped.x;
    if (!std::isfinite(x) || x < p.startX - 100.f)
        x = p.startX + seconds * 250.f;

    float ramp = std::min(1.f, static_cast<float>(index) / p.beats);
    float step = std::max(30.f, 60.f - 18.f * ramp);
    int floorCount = pattern.floor + ((ramp > .55f && index % 4 == 0) ? 1 : 0);
    int ceilingCount = pattern.ceiling + ((ramp > .72f && index % 5 == 0) ? 1 : 0);

    placeRun(editor, SPIKE, x, 90.f, floorCount, step, false);
    placeRun(editor, SPIKE, x + step * .35f, 300.f, ceilingCount, step, true);
    if (pattern.platform && index % 2 == 0)
        place(editor, BLOCK, x + step * 1.6f, index % 4 == 0 ? 165.f : 210.f);
    if (ramp > .35f && index % 8 == 6) {
        placeRun(editor, SPIKE, x + step * 2.2f, 90.f, 2, step * .7f, false);
        placeRun(editor, SPIKE, x + step * 2.2f, 300.f, 2, step * .7f, true);
    }
}

class GenerationLayer : public CCLayer {
    LevelEditorLayer* m_editor = nullptr;
    Plan m_plan;
    CCLabelBMFont* m_status = nullptr;
    CCSprite* m_fill = nullptr;
    int m_done = 0;
    bool m_finished = false;

    bool init(LevelEditorLayer* editor) {
        if (!CCLayer::init() || !editor) return false;
        m_editor = editor;
        m_plan = makePlan(editor);
        auto win = CCDirector::sharedDirector()->getWinSize();

        auto shade = CCLayerColor::create({0,0,0,170});
        shade->setContentSize(win);
        addChild(shade);

        auto panel = CCScale9Sprite::create("GJ_square01.png");
        panel->setContentSize({310.f,145.f});
        panel->setPosition({win.width/2.f,win.height/2.f});
        addChild(panel);

        auto title = CCLabelBMFont::create("TOP 1 GENERATOR","goldFont.fnt");
        title->setScale(.65f);
        title->setPosition({win.width/2.f,win.height/2.f+43.f});
        addChild(title);

        m_status = CCLabelBMFont::create("Preparing gameplay...","bigFont.fnt");
        m_status->setScale(.42f);
        m_status->setPosition({win.width/2.f,win.height/2.f+12.f});
        addChild(m_status);

        auto bar = CCScale9Sprite::create("GJ_progressBar_001.png");
        bar->setContentSize({240.f,12.f});
        bar->setPosition({win.width/2.f,win.height/2.f-20.f});
        addChild(bar);

        m_fill = CCSprite::create("white square.png");
        if (m_fill) {
            m_fill->setColor({80,220,120});
            m_fill->setAnchorPoint({0.f,.5f});
            m_fill->setScaleY(.22f);
            m_fill->setScaleX(.01f);
            m_fill->setPosition({win.width/2.f-115.f,win.height/2.f-20.f});
            addChild(m_fill);
        }

        auto hint = CCLabelBMFont::create(
            m_plan.existing ? "Extending the current level" : "Creating a new level",
            "chatFont.fnt");
        hint->setScale(.36f);
        hint->setPosition({win.width/2.f,win.height/2.f-49.f});
        addChild(hint);
        scheduleUpdate();
        return true;
    }

    void update(float) override {
        if (m_finished || !m_editor) return;
        constexpr int PER_FRAME = 5;
        for (int n=0; n<PER_FRAME && m_done<m_plan.beats; ++n)
            generateBeat(m_editor,m_plan,m_done++);
        float progress = static_cast<float>(m_done)/m_plan.beats;
        if (m_fill) m_fill->setScaleX(std::max(.01f,progress));
        if (m_status) {
            auto label = fmt::format("Generating layout... {}%",static_cast<int>(progress*100.f));
            m_status->setString(label.c_str());
        }
        if (m_done >= m_plan.beats) {
            m_finished = true;
            m_editor->updateOptions();
            if (m_status) m_status->setString("Top 1 generated!");
            unscheduleUpdate();
        }
    }

public:
    static GenerationLayer* create(LevelEditorLayer* editor) {
        auto ret = new GenerationLayer();
        if (ret && ret->init(editor)) { ret->autorelease(); return ret; }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

class $modify(Top1EditorUI, EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setID("top1-generator-menu"_spr);
        menu->setPosition({0.f,0.f});
        auto sprite = ButtonSprite::create("Create a Top 1","goldFont.fnt","GJ_button_01.png");
        sprite->setScale(.64f);
        auto button = CCMenuItemSpriteExtra::create(
            sprite,this,menu_selector(Top1EditorUI::onCreateTop1));
        button->setID("top1-generator-create-button"_spr);
        button->setPosition({win.width-112.f,win.height-62.f});
        menu->addChild(button);
        addChild(menu,999);
        return true;
    }

    void onCreateTop1(CCObject*) {
        if (!m_editorLayer) {
            FLAlertLayer::create("Top 1 Generator","The level editor is not available.","OK")->show();
            return;
        }
        if (auto layer = GenerationLayer::create(m_editorLayer))
            m_editorLayer->addChild(layer,10000);
    }
};
}
