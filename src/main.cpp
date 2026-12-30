#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include "generator.hpp"

using namespace geode::prelude;

static char const* const DIFFS[] = {
    "Easy", "Normal", "Hard", "Harder", "Insane",
    "Easy Demon", "Medium Demon", "Hard Demon", "Insane Demon", "Extreme Demon"
};
static char const* const MODES[] = {
    "Cube", "Ship", "Ball", "UFO", "Wave", "Robot", "Spider", "Swing"
};

struct Row { char const* key; char const* title; int def, min, max, step; };
static Row const ROWS[] = {
    {"difficulty", "Difficulty", 2, 0, 9, 1},
    {"sync", "Click sync %", 80, 0, 100, 10},
    {"bpm", "Song BPM", 140, 60, 240, 5},
    {"fun", "Fun level", 5, 1, 10, 1},
    {"seconds", "Length (sec)", 45, 15, 120, 15},
};

static int value(int i) {
    return std::clamp(
        Mod::get()->getSavedValue<int>(ROWS[i].key, ROWS[i].def), ROWS[i].min, ROWS[i].max);
}
static bool modeOn(int i) {
    bool def = i == 0 || i == 1 || i == 2 || i == 4;
    return Mod::get()->getSavedValue<bool>(std::string("mode-") + MODES[i], def);
}

class LayPopup : public Popup {
protected:
    EditorUI* m_ui = nullptr;
    CCLabelBMFont* m_values[5] = {};
    CCMenu* m_menu = nullptr;

    CCLabelBMFont* label(char const* text, float px, float py, float scale) {
        auto l = CCLabelBMFont::create(text, "bigFont.fnt");
        l->setScale(scale);
        l->setPosition({px, py});
        m_mainLayer->addChild(l);
        return l;
    }

    void toggle(char const* text, float px, float py, int tag, bool on) {
        auto t = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(LayPopup::onToggle), .5f);
        t->setTag(tag);
        t->setPosition({px, py});
        t->toggle(on);
        m_menu->addChild(t);
        auto l = label(text, px + 13, py, .32f);
        l->setAnchorPoint({0.f, .5f});
    }

    void refresh() {
        for (int i = 0; i < 5; i++) {
            auto s = i == 0 ? std::string(DIFFS[value(0)]) : std::to_string(value(i));
            m_values[i]->setString(s.c_str());
            m_values[i]->limitLabelWidth(100.f, .45f, .1f);
        }
    }

    bool init(EditorUI* ui) {
        if (!Popup::init(360.f, 290.f)) return false;
        m_ui = ui;
        this->setTitle("Lay xd Generator");
        m_menu = CCMenu::create();
        m_menu->setPosition({0, 0});
        m_menu->setContentSize(m_mainLayer->getContentSize());
        m_mainLayer->addChild(m_menu);

        for (int i = 0; i < 5; i++) {
            float py = 248.f - i * 24;
            label(ROWS[i].title, 90, py, .4f);
            for (int dir : {-1, 1}) {
                auto spr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
                spr->setScale(.45f);
                spr->setFlipX(dir > 0);
                auto btn = CCMenuItemSpriteExtra::create(
                    spr, this, menu_selector(LayPopup::onStep));
                btn->setTag(dir * (i + 1));
                btn->setPosition({250.f + dir * 68, py});
                m_menu->addChild(btn);
            }
            m_values[i] = label("", 250, py, .45f);
        }
        for (int i = 0; i < 8; i++)
            toggle(MODES[i], 32.f + (i % 4) * 84, 118.f - (i / 4) * 27, i, modeOn(i));
        toggle("Speed changes", 118, 63, 100,
            Mod::get()->getSavedValue<bool>("speeds", true));

        auto gen = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Generate"), this, menu_selector(LayPopup::onGenerate));
        gen->setPosition({180, 28});
        m_menu->addChild(gen);
        refresh();
        return true;
    }

    void onStep(CCObject* sender) {
        int tag = sender->getTag();
        int i = std::abs(tag) - 1;
        int v = std::clamp(value(i) + (tag > 0 ? 1 : -1) * ROWS[i].step, ROWS[i].min, ROWS[i].max);
        Mod::get()->setSavedValue<int>(ROWS[i].key, v);
        refresh();
    }

    void onToggle(CCObject* sender) {
        auto t = static_cast<CCMenuItemToggler*>(sender);
        bool on = !t->isToggled(); // state flips after the callback
        if (t->getTag() == 100) Mod::get()->setSavedValue<bool>("speeds", on);
        else Mod::get()->setSavedValue<bool>(std::string("mode-") + MODES[t->getTag()], on);
    }

    void onGenerate(CCObject*) {
        lay::Options o;
        o.difficulty = value(0);
        o.sync = value(1);
        o.bpm = value(2);
        o.fun = value(3);
        o.seconds = value(4);
        o.speedChanges = Mod::get()->getSavedValue<bool>("speeds", true);
        bool any = false;
        for (int i = 0; i < 8; i++) any |= o.modes[i] = modeOn(i);
        if (!any) {
            FLAlertLayer::create("Lay xd", "Enable at least one gamemode.", "OK")->show();
            return;
        }

        auto editor = m_ui->m_editorLayer;
        float maxX = 300;
        for (auto obj : CCArrayExt<GameObject*>(editor->m_objects))
            maxX = std::max(maxX, obj->getPositionX());

        std::random_device rd;
        lay::Generator generator(
            o, Mod::get()->getSettingValue<int64_t>("block-id"), maxX + 300, rd());
        auto data = generator.run();
        editor->createObjectsFromString(data, false, false);
        m_ui->updateButtons();

        this->onClose(nullptr);
        Notification::create("Layout generated", NotificationIcon::Success)->show();
    }

public:
    static LayPopup* create(EditorUI* ui) {
        auto p = new LayPopup;
        if (p->init(ui)) {
            p->autorelease();
            return p;
        }
        delete p;
        return nullptr;
    }
};

class $modify(LayEditorUI, EditorUI) {
    bool init(LevelEditorLayer* layer) {
        if (!EditorUI::init(layer)) return false;

        auto spr = CCSprite::create("lay_btn.png"_spr);
        if (!spr) return true;
        spr->setScale(40.f / spr->getContentSize().width);
        auto btn = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(LayEditorUI::onLay));
        btn->setID("lay-button"_spr);

        if (auto menu = this->getChildByID("editor-buttons-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto size = CCDirector::get()->getWinSize();
            auto own = CCMenu::create();
            own->setPosition({size.width - 30, size.height / 2});
            own->addChild(btn);
            this->addChild(own, 100);
        }
        return true;
    }

    void onLay(CCObject*) {
        LayPopup::create(this)->show();
    }
};
