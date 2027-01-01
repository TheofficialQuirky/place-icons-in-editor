#include "IconCustomizerPopup.hpp"
using namespace geode::prelude;
namespace {
    constexpr const char* MODE_BTN_SPRITES_OFF[] = {
        "gj_iconBtn_off_001.png", "gj_shipBtn_off_001.png",
        "gj_ballBtn_off_001.png", "gj_birdBtn_off_001.png",
        "gj_dartBtn_off_001.png", "gj_robotBtn_off_001.png",
        "gj_spiderBtn_off_001.png", "gj_swingBtn_off_001.png"
    };
    constexpr const char* MODE_BTN_SPRITES_ON[] = {
        "gj_iconBtn_on_001.png", "gj_shipBtn_on_001.png",
        "gj_ballBtn_on_001.png", "gj_birdBtn_on_001.png",
        "gj_dartBtn_on_001.png", "gj_robotBtn_on_001.png",
        "gj_spiderBtn_on_001.png", "gj_swingBtn_on_001.png"
    };
    CCNode* makeFixedIconCell(int id, int mode, float boxSize, float iconScale, bool selected) {
        auto cell = CCNode::create();
        cell->setContentSize({boxSize, boxSize});
        cell->setAnchorPoint({0.5f, 0.5f});
        if (selected) {
            auto bg = CCSprite::createWithSpriteFrameName("GJ_select_001.png");
            bg->setScale(boxSize / bg->getContentSize().width);
            bg->setPosition({boxSize / 2.f, boxSize / 2.f});
            cell->addChild(bg);
        }
        auto sp = SimplePlayer::create(id);
        sp->updatePlayerFrame(id, MODE_TYPES[std::clamp(mode, 0, 7)]);
        sp->setScale(iconScale);
        sp->setPosition({boxSize / 2.f, boxSize / 2.f});
        cell->addChild(sp);
        return cell;
    }
    class IconSelectSubPopup : public geode::Popup {
    protected:
        int m_gamemode = 0;
        int m_selectedID = 1;
        int m_page = 0;
        std::function<void(int)> m_onPick;
        CCMenu* m_gridMenu = nullptr;
        CCLabelBMFont* m_pageLabel = nullptr;
        bool init(int gamemode, int currentID, std::function<void(int)> onPick) {
            if (!Popup::init(410.f, 255.f)) return false;
            m_gamemode = std::clamp(gamemode, 0, 7);
            m_selectedID = std::max(1, currentID);
            m_onPick = std::move(onPick);
            m_page = (m_selectedID - 1) / 27;
            this->setTitle("Select Icon");
            auto size = m_mainLayer->getContentSize();
            m_gridMenu = CCMenu::create();
            m_gridMenu->setPosition({size.width / 2.f, size.height / 2.f + 6.f});
            m_mainLayer->addChild(m_gridMenu);
            auto navMenu = CCMenu::create();
            navMenu->setPosition({size.width / 2.f, 24.f});
            m_mainLayer->addChild(navMenu);
            auto prevSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
            prevSpr->setScale(0.85f);
            auto prevBtn = CCMenuItemSpriteExtra::create(prevSpr, this, menu_selector(IconSelectSubPopup::onPrev));
            prevBtn->setPosition({-80.f, 0.f});
            navMenu->addChild(prevBtn);
            m_pageLabel = CCLabelBMFont::create("", "bigFont.fnt");
            m_pageLabel->setScale(0.45f);
            navMenu->addChild(m_pageLabel);
            auto nextSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
            nextSpr->setScale(0.85f);
            auto nextBtn = CCMenuItemSpriteExtra::create(nextSpr, this, menu_selector(IconSelectSubPopup::onNext));
            nextBtn->setPosition({80.f, 0.f});
            navMenu->addChild(nextBtn);
            this->rebuildGrid();
            return true;
        }
        void rebuildGrid() {
            m_gridMenu->removeAllChildren();
            int maxIcons = std::max(1, getMaxIconsForMode(m_gamemode));
            int maxPages = std::max(1, (maxIcons + 26) / 27);
            m_page = ((m_page % maxPages) + maxPages) % maxPages;
            int startID = m_page * 27 + 1;
            for (int i = 0; i < 27; ++i) {
                int id = startID + i;
                if (id > maxIcons) break;
                int row = i / 9;
                int col = i % 9;
                auto cell = makeFixedIconCell(id, m_gamemode, 36.f, 0.8f, id == m_selectedID);
                auto btn = CCMenuItemSpriteExtra::create(cell, this, menu_selector(IconSelectSubPopup::onChoose));
                btn->setTag(id);
                btn->setPosition({(col - 4.f) * 40.f, (1.f - row) * 42.f});
                m_gridMenu->addChild(btn);
            }
            m_pageLabel->setString(("Page " + std::to_string(m_page + 1) + " / " + std::to_string(maxPages)).c_str());
        }
        void onPrev(CCObject*) {
            int maxPages = std::max(1, (getMaxIconsForMode(m_gamemode) + 26) / 27);
            m_page = (m_page - 1 + maxPages) % maxPages;
            this->rebuildGrid();
        }
        void onNext(CCObject*) {
            int maxPages = std::max(1, (getMaxIconsForMode(m_gamemode) + 26) / 27);
            m_page = (m_page + 1) % maxPages;
            this->rebuildGrid();
        }
        void onChoose(CCObject* sender) {
            if (m_onPick) m_onPick(sender->getTag());
            this->onClose(nullptr);
        }
    public:
        static IconSelectSubPopup* create(int gamemode, int currentID, std::function<void(int)> onPick) {
            auto ret = new IconSelectSubPopup();
            if (ret->init(gamemode, currentID, std::move(onPick))) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };
    class ColorSelectSubPopup : public geode::Popup {
    protected:
        std::function<void(int)> m_onPick;
        bool init(const char* title, int currentColor, std::function<void(int)> onPick) {
            if (!Popup::init(410.f, 240.f)) return false;
            m_onPick = std::move(onPick);
            this->setTitle(title);
            auto size = m_mainLayer->getContentSize();
            auto menu = CCMenu::create();
            menu->setPosition({size.width / 2.f, size.height / 2.f - 8.f});
            m_mainLayer->addChild(menu);
            auto gm = GameManager::sharedState();
            int cols = 18;
            int rows = (TOTAL_GD_COLORS + cols - 1) / cols;
            for (int c = 0; c < TOTAL_GD_COLORS; ++c) {
                int row = c / cols;
                int col = c % cols;
                auto swatch = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
                swatch->setColor(gm->colorForIdx(c));
                swatch->setScale(0.56f);
                if (c == currentColor) {
                    auto sel = CCSprite::createWithSpriteFrameName("GJ_select_001.png");
                    sel->setPosition(swatch->getContentSize() / 2.f);
                    swatch->addChild(sel);
                }
                auto btn = CCMenuItemSpriteExtra::create(swatch, this, menu_selector(ColorSelectSubPopup::onChoose));
                btn->setTag(c);
                btn->setPosition({(col - (cols - 1) / 2.f) * 20.5f, ((rows - 1) / 2.f - row) * 24.f});
                menu->addChild(btn);
            }
            return true;
        }
        void onChoose(CCObject* sender) {
            if (m_onPick) m_onPick(sender->getTag());
            this->onClose(nullptr);
        }
    public:
        static ColorSelectSubPopup* create(const char* title, int currentColor, std::function<void(int)> onPick) {
            auto ret = new ColorSelectSubPopup();
            if (ret->init(title, currentColor, std::move(onPick))) {
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }
    };
}
bool IconCustomizerPopup::init(PlacedIconConfig cfg, std::function<void(PlacedIconConfig const&)> onChanged) {
    if (!Popup::init(390.f, 255.f)) return false;
    m_cfg = cfg;
    m_onChanged = std::move(onChanged);
    this->setTitle("Customize Placed Icon");
    auto size = m_mainLayer->getContentSize();
    m_preview = SimplePlayer::create(1);
    m_preview->setPosition({size.width / 2.f, size.height - 56.f});
    m_mainLayer->addChild(m_preview);
    m_modeMenu = CCMenu::create();
    m_modeMenu->setPosition({size.width / 2.f, size.height - 104.f});
    m_mainLayer->addChild(m_modeMenu);
    m_cardsMenu = CCMenu::create();
    m_cardsMenu->setPosition({size.width / 2.f, 82.f});
    m_mainLayer->addChild(m_cardsMenu);
    auto bottomMenu = CCMenu::create();
    bottomMenu->setPosition({size.width / 2.f, 24.f});
    m_mainLayer->addChild(bottomMenu);
    m_glowToggle = CCMenuItemToggler::createWithStandardSprites(
        this, menu_selector(IconCustomizerPopup::onToggleGlow), 0.65f
    );
    m_glowToggle->toggle(m_cfg.hasGlow);
    m_glowToggle->setPosition({-135.f, 0.f});
    bottomMenu->addChild(m_glowToggle);
    auto glowText = CCLabelBMFont::create("Glow", "bigFont.fnt");
    glowText->setScale(0.4f);
    glowText->setPosition({-102.f, 0.f});
    bottomMenu->addChild(glowText);
    auto miniToggle = CCMenuItemToggler::createWithStandardSprites(
        this, menu_selector(IconCustomizerPopup::onToggleMini), 0.65f
    );
    miniToggle->toggle(m_cfg.isMini);
    miniToggle->setPosition({-55.f, 0.f});
    bottomMenu->addChild(miniToggle);
    auto miniText = CCLabelBMFont::create("Mini", "bigFont.fnt");
    miniText->setScale(0.4f);
    miniText->setPosition({-25.f, 0.f});
    bottomMenu->addChild(miniText);
    auto copySpr = ButtonSprite::create("Use My Icon", "goldFont.fnt", "GJ_button_04.png", 0.65f);
    auto copyBtn = CCMenuItemSpriteExtra::create(copySpr, this, menu_selector(IconCustomizerPopup::onUseMyIcon));
    copyBtn->setPosition({95.f, 0.f});
    bottomMenu->addChild(copyBtn);
    m_noElasticity = true;
    this->syncUI();
    return true;
}
void IconCustomizerPopup::rebuildSelectors() {
    m_modeMenu->removeAllChildren();
    int activeMode = std::clamp(m_cfg.gamemode, 0, 7);
    for (int i = 0; i < 8; ++i) {
        const char* frameName = (i == activeMode) ? MODE_BTN_SPRITES_ON[i] : MODE_BTN_SPRITES_OFF[i];
        auto spr = CCSprite::createWithSpriteFrameName(frameName);
        spr->setScale(0.82f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(IconCustomizerPopup::onSelectMode));
        btn->setTag(i);
        btn->setPosition({(i - 3.5f) * 40.f, 0.f});
        m_modeMenu->addChild(btn);
    }
    m_cardsMenu->removeAllChildren();
    auto gm = GameManager::sharedState();
    auto addCard = [&](const char* label, CCNode* visual, float x, SEL_MenuHandler cb) {
        auto box = CCNode::create();
        box->setContentSize({78.f, 64.f});
        box->setAnchorPoint({0.5f, 0.5f});
        auto title = CCLabelBMFont::create(label, "goldFont.fnt");
        title->setScale(0.45f);
        title->setPosition({39.f, 54.f});
        box->addChild(title);
        visual->setPosition({39.f, 24.f});
        box->addChild(visual);
        auto btn = CCMenuItemSpriteExtra::create(box, this, cb);
        btn->setPosition({x, 0.f});
        m_cardsMenu->addChild(btn);
    };
    addCard("Icon", makeFixedIconCell(m_cfg.iconID, activeMode, 38.f, 0.85f, false), -126.f, menu_selector(IconCustomizerPopup::onOpenIconMenu));
    auto c1 = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
    c1->setColor(gm->colorForIdx(m_cfg.primaryColor));
    c1->setScale(0.95f);
    addCard("Color 1", c1, -42.f, menu_selector(IconCustomizerPopup::onOpenCol1));
    auto c2 = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
    c2->setColor(gm->colorForIdx(m_cfg.secondaryColor));
    c2->setScale(0.95f);
    addCard("Color 2", c2, 42.f, menu_selector(IconCustomizerPopup::onOpenCol2));
    auto cg = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
    cg->setColor(gm->colorForIdx(m_cfg.glowColor));
    cg->setScale(0.95f);
    addCard("Glow", cg, 126.f, menu_selector(IconCustomizerPopup::onOpenGlowCol));
}
void IconCustomizerPopup::openColorPicker(const char* title, int current, int PlacedIconConfig::* field) {
    if (auto pop = ColorSelectSubPopup::create(title, current, [this, field](int c) {
        m_cfg.*field = c;
        this->syncUI();
    })) {
        pop->show();
    }
}
void IconCustomizerPopup::onSelectMode(CCObject* sender) {
    m_cfg.gamemode = sender->getTag();
    m_cfg.iconID = 1;
    this->syncUI();
}
void IconCustomizerPopup::onOpenIconMenu(CCObject*) {
    if (auto pop = IconSelectSubPopup::create(m_cfg.gamemode, m_cfg.iconID, [this](int pickedID) {
        m_cfg.iconID = pickedID;
        this->syncUI();
    })) {
        pop->show();
    }
}
void IconCustomizerPopup::onOpenCol1(CCObject*) {
    this->openColorPicker("Select Primary Color", m_cfg.primaryColor, &PlacedIconConfig::primaryColor);
}
void IconCustomizerPopup::onOpenCol2(CCObject*) {
    this->openColorPicker("Select Secondary Color", m_cfg.secondaryColor, &PlacedIconConfig::secondaryColor);
}
void IconCustomizerPopup::onOpenGlowCol(CCObject*) {
    this->openColorPicker("Select Glow Color", m_cfg.glowColor, &PlacedIconConfig::glowColor);
}
void IconCustomizerPopup::onToggleGlow(CCObject*) {
    m_cfg.hasGlow = !m_cfg.hasGlow;
    this->syncUI();
}
void IconCustomizerPopup::onToggleMini(CCObject*) {
    m_cfg.isMini = !m_cfg.isMini;
    this->syncUI();
}
void IconCustomizerPopup::onUseMyIcon(CCObject*) {
    auto gm = GameManager::sharedState();
    m_cfg.primaryColor = gm->getPlayerColor();
    m_cfg.secondaryColor = gm->getPlayerColor2();
    m_cfg.glowColor = gm->getPlayerGlowColor();
    m_cfg.hasGlow = gm->getPlayerGlow();
    switch (m_cfg.gamemode) {
        case 1: m_cfg.iconID = gm->getPlayerShip(); break;
        case 2: m_cfg.iconID = gm->getPlayerBall(); break;
        case 3: m_cfg.iconID = gm->getPlayerBird(); break;
        case 4: m_cfg.iconID = gm->getPlayerDart(); break;
        case 5: m_cfg.iconID = gm->getPlayerRobot(); break;
        case 6: m_cfg.iconID = gm->getPlayerSpider(); break;
        case 7: m_cfg.iconID = gm->getPlayerSwing(); break;
        default: m_cfg.iconID = gm->getPlayerFrame(); break;
    }
    m_glowToggle->toggle(m_cfg.hasGlow);
    this->syncUI();
}
void IconCustomizerPopup::syncUI() {
    applyIconStyle(m_preview, m_cfg);
    m_preview->setScale(m_cfg.isMini ? 0.72f : 1.2f);
    this->rebuildSelectors();
    if (m_onChanged) m_onChanged(m_cfg);
}
IconCustomizerPopup* IconCustomizerPopup::create(
    PlacedIconConfig cfg,
    std::function<void(PlacedIconConfig const&)> onChanged
) {
    auto ret = new IconCustomizerPopup();
    if (ret->init(cfg, std::move(onChanged))) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}
