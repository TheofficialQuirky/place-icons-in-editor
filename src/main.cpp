#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <unordered_map>
#include <unordered_set>

using namespace geode::prelude;

static constexpr int ANCHOR_OBJ_ID = 211;

struct PlacedIconConfig {
    int gamemode = 0;
    int iconID = 1;
    int primaryColor = 0;
    int secondaryColor = 3;
    int glowColor = 3;
    bool hasGlow = false;
    bool isMini = false;

    bool operator==(PlacedIconConfig const&) const = default;
};

template <>
struct matjson::Serialize<PlacedIconConfig> {
    static Result<PlacedIconConfig> fromJson(matjson::Value const& val) {
        PlacedIconConfig cfg;
        cfg.gamemode = val["gamemode"].asInt().unwrapOr(0);
        cfg.iconID = val["iconID"].asInt().unwrapOr(1);
        cfg.primaryColor = val["primaryColor"].asInt().unwrapOr(0);
        cfg.secondaryColor = val["secondaryColor"].asInt().unwrapOr(3);
        cfg.glowColor = val["glowColor"].asInt().unwrapOr(3);
        cfg.hasGlow = val["hasGlow"].asBool().unwrapOr(false);
        cfg.isMini = val["isMini"].asBool().unwrapOr(false);
        return Ok(cfg);
    }

    static matjson::Value toJson(PlacedIconConfig const& cfg) {
        return matjson::makeObject({
            {"gamemode", cfg.gamemode},
            {"iconID", cfg.iconID},
            {"primaryColor", cfg.primaryColor},
            {"secondaryColor", cfg.secondaryColor},
            {"glowColor", cfg.glowColor},
            {"hasGlow", cfg.hasGlow},
            {"isMini", cfg.isMini}
        });
    }
};

using LevelIconMap = std::unordered_map<std::string, PlacedIconConfig>;

static constexpr IconType MODE_TYPES[] = {
    IconType::Cube, IconType::Ship, IconType::Ball, IconType::Ufo,
    IconType::Wave, IconType::Robot, IconType::Spider, IconType::Swing
};

static int getMaxIconsForMode(int mode) {
    auto gm = GameManager::sharedState();
    switch (mode) {
        case 1: return gm->countForType(IconType::Ship);
        case 2: return gm->countForType(IconType::Ball);
        case 3: return gm->countForType(IconType::Ufo);
        case 4: return gm->countForType(IconType::Wave);
        case 5: return gm->countForType(IconType::Robot);
        case 6: return gm->countForType(IconType::Spider);
        case 7: return gm->countForType(IconType::Swing);
        default: return gm->countForType(IconType::Cube);
    }
}

static std::string getLevelKey(GJGameLevel* level) {
    if (!level) return "icons_temp";
    int id = level->m_levelID.value();
    if (id > 0) return "icons_online_" + std::to_string(id);
    return "icons_local_" + std::string(level->m_levelName);
}

static std::string getCoordKey(GameObject* obj) {
    int x = static_cast<int>(std::round(obj->getPositionX() * 10.f));
    int y = static_cast<int>(std::round(obj->getPositionY() * 10.f));
    return std::to_string(x) + "_" + std::to_string(y);
}

static void applyIconStyle(SimplePlayer* player, PlacedIconConfig const& cfg) {
    if (!player) return;
    auto gm = GameManager::sharedState();
    int mode = std::clamp(cfg.gamemode, 0, 7);
    player->updatePlayerFrame(cfg.iconID, MODE_TYPES[mode]);
    player->setColor(gm->colorForIdx(cfg.primaryColor));
    player->setSecondColor(gm->colorForIdx(cfg.secondaryColor));
    player->m_hasGlowOutline = cfg.hasGlow;
    if (cfg.hasGlow) {
        player->enableCustomGlowColor(gm->colorForIdx(cfg.glowColor));
    } else {
        player->disableCustomGlowColor();
    }
    player->updateColors();
}

class IconCustomizerPopup : public geode::Popup {
protected:
    PlacedIconConfig m_cfg;
    int m_targetUID = 0;
    GJBaseGameLayer* m_gameLayer = nullptr;

    int m_iconPage = 0;
    int m_activeColorSlot = 0;

    SimplePlayer* m_preview = nullptr;
    CCMenu* m_modeMenu = nullptr;
    CCMenu* m_iconGridMenu = nullptr;
    CCMenu* m_colorGridMenu = nullptr;
    CCLabelBMFont* m_pageLabel = nullptr;
    CCMenuItemToggler* m_glowToggle = nullptr;

    bool init(GJBaseGameLayer* gameLayer, int uid, PlacedIconConfig cfg) {
        if (!Popup::init(420.f, 285.f)) return false;

        m_gameLayer = gameLayer;
        m_targetUID = uid;
        m_cfg = cfg;
        m_iconPage = std::max(0, (m_cfg.iconID - 1) / 14);
        this->setTitle("Customize Placed Icon");

        auto size = m_mainLayer->getContentSize();

        m_preview = SimplePlayer::create(1);
        m_preview->setPosition({55.f, size.height - 54.f});
        m_mainLayer->addChild(m_preview);

        m_modeMenu = CCMenu::create();
        m_modeMenu->setPosition({245.f, size.height - 46.f});
        m_mainLayer->addChild(m_modeMenu);

        for (int i = 0; i < 8; ++i) {
            auto sp = SimplePlayer::create(1);
            sp->updatePlayerFrame(1, MODE_TYPES[i]);
            sp->setScale(0.55f);
            auto spr = ButtonSprite::create(sp, 26, true, 26, "GJ_button_01.png", 1.f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(IconCustomizerPopup::onSelectMode));
            btn->setTag(i);
            btn->setPosition({(i - 3.5f) * 34.f, 0.f});
            m_modeMenu->addChild(btn);
        }

        m_iconGridMenu = CCMenu::create();
        m_iconGridMenu->setPosition({size.width / 2.f, size.height - 108.f});
        m_mainLayer->addChild(m_iconGridMenu);

        auto pageMenu = CCMenu::create();
        pageMenu->setPosition({size.width / 2.f, size.height - 152.f});
        m_mainLayer->addChild(pageMenu);

        auto prevSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
        prevSpr->setScale(0.75f);
        auto prevBtn = CCMenuItemSpriteExtra::create(prevSpr, this, menu_selector(IconCustomizerPopup::onPrevPage));
        prevBtn->setPosition({-65.f, 0.f});
        pageMenu->addChild(prevBtn);

        m_pageLabel = CCLabelBMFont::create("Page 1", "bigFont.fnt");
        m_pageLabel->setScale(0.38f);
        pageMenu->addChild(m_pageLabel);

        auto nextSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
        nextSpr->setScale(0.75f);
        auto nextBtn = CCMenuItemSpriteExtra::create(nextSpr, this, menu_selector(IconCustomizerPopup::onNextPage));
        nextBtn->setPosition({65.f, 0.f});
        pageMenu->addChild(nextBtn);

        auto slotMenu = CCMenu::create();
        slotMenu->setPosition({size.width / 2.f, 106.f});
        m_mainLayer->addChild(slotMenu);

        const char* slotNames[3] = {"Color 1", "Color 2", "Glow Col"};
        for (int s = 0; s < 3; ++s) {
            auto spr = ButtonSprite::create(slotNames[s], "goldFont.fnt", "GJ_button_04.png", 0.55f);
            auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(IconCustomizerPopup::onSelectColorSlot));
            btn->setTag(s);
            btn->setPosition({(s - 1) * 85.f, 0.f});
            slotMenu->addChild(btn);
        }

        m_colorGridMenu = CCMenu::create();
        m_colorGridMenu->setPosition({size.width / 2.f, 64.f});
        m_mainLayer->addChild(m_colorGridMenu);

        auto gm = GameManager::sharedState();
        for (int c = 0; c < 54; ++c) {
            int row = c / 18;
            int col = c % 18;
            auto swatch = CCSprite::createWithSpriteFrameName("GJ_colorBtn_001.png");
            swatch->setColor(gm->colorForIdx(c));
            swatch->setScale(0.52f);
            auto btn = CCMenuItemSpriteExtra::create(swatch, this, menu_selector(IconCustomizerPopup::onPickColor));
            btn->setTag(c);
            btn->setPosition({(col - 8.5f) * 20.f, (1 - row) * 20.f});
            m_colorGridMenu->addChild(btn);
        }

        auto bottomMenu = CCMenu::create();
        bottomMenu->setPosition({size.width / 2.f, 22.f});
        m_mainLayer->addChild(bottomMenu);

        m_glowToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(IconCustomizerPopup::onToggleGlow), 0.6f
        );
        m_glowToggle->toggle(m_cfg.hasGlow);
        m_glowToggle->setPosition({-150.f, 0.f});
        bottomMenu->addChild(m_glowToggle);

        auto glowText = CCLabelBMFont::create("Glow", "bigFont.fnt");
        glowText->setScale(0.38f);
        glowText->setPosition({-120.f, 0.f});
        bottomMenu->addChild(glowText);

        auto miniToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(IconCustomizerPopup::onToggleMini), 0.6f
        );
        miniToggle->toggle(m_cfg.isMini);
        miniToggle->setPosition({-75.f, 0.f});
        bottomMenu->addChild(miniToggle);

        auto miniText = CCLabelBMFont::create("Mini", "bigFont.fnt");
        miniText->setScale(0.38f);
        miniText->setPosition({-48.f, 0.f});
        bottomMenu->addChild(miniText);

        auto copySpr = ButtonSprite::create("Use My Icon", "goldFont.fnt", "GJ_button_04.png", 0.6f);
        auto copyBtn = CCMenuItemSpriteExtra::create(copySpr, this, menu_selector(IconCustomizerPopup::onUseMyIcon));
        copyBtn->setPosition({105.f, 0.f});
        bottomMenu->addChild(copyBtn);

        this->rebuildIconGrid();
        this->syncUI();
        return true;
    }

    void rebuildIconGrid() {
        m_iconGridMenu->removeAllChildren();
        int maxIcons = std::max(1, getMaxIconsForMode(m_cfg.gamemode));
        int maxPages = (maxIcons + 13) / 14;
        m_iconPage = std::clamp(m_iconPage, 0, std::max(0, maxPages - 1));

        int startID = m_iconPage * 14 + 1;
        for (int i = 0; i < 14; ++i) {
            int id = startID + i;
            if (id > maxIcons) break;

            int row = i / 7;
            int col = i % 7;

            auto sp = SimplePlayer::create(id);
            sp->updatePlayerFrame(id, MODE_TYPES[std::clamp(m_cfg.gamemode, 0, 7)]);
            sp->setScale(0.75f);

            auto btn = CCMenuItemSpriteExtra::create(sp, this, menu_selector(IconCustomizerPopup::onPickIcon));
            btn->setTag(id);
            btn->setPosition({(col - 3.f) * 44.f, (0.5f - row) * 34.f});
            m_iconGridMenu->addChild(btn);
        }

        m_pageLabel->setString(("Page " + std::to_string(m_iconPage + 1) + "/" + std::to_string(std::max(1, maxPages))).c_str());
    }

    void onSelectMode(CCObject* sender) {
        m_cfg.gamemode = sender->getTag();
        m_cfg.iconID = 1;
        m_iconPage = 0;
        this->rebuildIconGrid();
        this->syncUI();
    }

    void onPrevPage(CCObject*) {
        m_iconPage = std::max(0, m_iconPage - 1);
        this->rebuildIconGrid();
    }

    void onNextPage(CCObject*) {
        int maxIcons = std::max(1, getMaxIconsForMode(m_cfg.gamemode));
        int maxPages = (maxIcons + 13) / 14;
        if (m_iconPage + 1 < maxPages) {
            m_iconPage++;
            this->rebuildIconGrid();
        }
    }

    void onPickIcon(CCObject* sender) {
        m_cfg.iconID = sender->getTag();
        this->syncUI();
    }

    void onSelectColorSlot(CCObject* sender) {
        m_activeColorSlot = sender->getTag();
    }

    void onPickColor(CCObject* sender) {
        int colorIdx = sender->getTag();
        if (m_activeColorSlot == 0) m_cfg.primaryColor = colorIdx;
        else if (m_activeColorSlot == 1) m_cfg.secondaryColor = colorIdx;
        else m_cfg.glowColor = colorIdx;
        this->syncUI();
    }

    void onToggleGlow(CCObject*) {
        m_cfg.hasGlow = !m_cfg.hasGlow;
        this->syncUI();
    }

    void onToggleMini(CCObject*) {
        m_cfg.isMini = !m_cfg.isMini;
        this->syncUI();
    }

    void onUseMyIcon(CCObject*) {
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

        m_iconPage = std::max(0, (m_cfg.iconID - 1) / 14);
        m_glowToggle->toggle(m_cfg.hasGlow);
        this->rebuildIconGrid();
        this->syncUI();
    }

    void syncUI();

public:
    static IconCustomizerPopup* create(GJBaseGameLayer* gameLayer, int uid, PlacedIconConfig cfg) {
        auto ret = new IconCustomizerPopup();
        if (ret->init(gameLayer, uid, cfg)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(IconSyncBaseLayer, GJBaseGameLayer) {
    struct Fields {
        LevelIconMap m_savedByCoord;
        std::unordered_map<int, PlacedIconConfig> m_configs;
        std::unordered_map<int, std::string> m_coordKeys;
        std::unordered_map<int, Ref<SimplePlayer>> m_sprites;
        std::unordered_set<int> m_seenIDs;
        bool m_loaded = false;
        bool m_dirty = false;
        bool m_forceRefresh = false;
    };

    void ensureLoaded() {
        if (m_fields->m_loaded || !m_level) return;
        m_fields->m_savedByCoord = Mod::get()->getSavedValue<LevelIconMap>(getLevelKey(m_level), LevelIconMap{});
        m_fields->m_loaded = true;
    }

    void saveIfDirty() {
        if (!m_fields->m_dirty || !m_level) return;
        LevelIconMap out;
        for (auto const& [uid, cfg] : m_fields->m_configs) {
            auto it = m_fields->m_coordKeys.find(uid);
            if (it != m_fields->m_coordKeys.end()) {
                out[it->second] = cfg;
            }
        }
        m_fields->m_savedByCoord = std::move(out);
        Mod::get()->setSavedValue(getLevelKey(m_level), m_fields->m_savedByCoord);
        m_fields->m_dirty = false;
    }

    void update(float dt) {
        GJBaseGameLayer::update(dt);
        if (!m_objects || !m_objectLayer || !m_level) return;

        this->ensureLoaded();
        m_fields->m_seenIDs.clear();

        for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
            if (!obj || !obj->getParent() || obj->m_objectID != ANCHOR_OBJ_ID) continue;

            int uid = obj->m_uniqueID;
            auto cfgIt = m_fields->m_configs.find(uid);
            if (cfgIt == m_fields->m_configs.end()) {
                auto coord = getCoordKey(obj);
                auto savedIt = m_fields->m_savedByCoord.find(coord);
                if (savedIt == m_fields->m_savedByCoord.end()) continue;

                cfgIt = m_fields->m_configs.emplace(uid, savedIt->second).first;
                m_fields->m_coordKeys[uid] = coord;
            }

            m_fields->m_seenIDs.insert(uid);

            if (m_isEditor) {
                auto coord = getCoordKey(obj);
                auto& prev = m_fields->m_coordKeys[uid];
                if (prev != coord) {
                    prev = std::move(coord);
                    m_fields->m_dirty = true;
                }
            }

            obj->m_isNoTouch = true;
            obj->setOpacity(0);

            auto const& cfg = cfgIt->second;
            auto& sprite = m_fields->m_sprites[uid];
            if (!sprite || m_fields->m_forceRefresh) {
                if (sprite && sprite->getParent()) sprite->removeFromParent();
                auto sp = SimplePlayer::create(cfg.iconID);
                applyIconStyle(sp, cfg);
                m_objectLayer->addChild(sp, obj->getZOrder() + 1);
                sprite = sp;
            }

            float mult = cfg.isMini ? 0.6f : 1.0f;
            sprite->setPosition(obj->getPosition());
            sprite->setRotation(obj->getRotation());
            sprite->setScaleX(obj->getScaleX() * mult * (obj->isFlipX() ? -1.f : 1.f));
            sprite->setScaleY(obj->getScaleY() * mult * (obj->isFlipY() ? -1.f : 1.f));
            sprite->setVisible(obj->isVisible());
        }

        m_fields->m_forceRefresh = false;

        for (auto it = m_fields->m_sprites.begin(); it != m_fields->m_sprites.end();) {
            if (!m_fields->m_seenIDs.contains(it->first)) {
                if (it->second && it->second->getParent()) {
                    it->second->removeFromParent();
                }
                m_fields->m_configs.erase(it->first);
                m_fields->m_coordKeys.erase(it->first);
                m_fields->m_dirty = true;
                it = m_fields->m_sprites.erase(it);
            } else {
                ++it;
            }
        }

        if (m_isEditor) this->saveIfDirty();
    }

    void updateDebugDraw() {
        GJBaseGameLayer::updateDebugDraw();
        if (!m_isEditor || !m_debugDrawNode || !m_objects || !m_level) return;

        for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
            if (!obj || !obj->getParent() || obj->m_objectID != ANCHOR_OBJ_ID) continue;
            auto cfgIt = m_fields->m_configs.find(obj->m_uniqueID);
            if (cfgIt == m_fields->m_configs.end()) continue;

            float base = cfgIt->second.isMini ? 18.f : 30.f;
            float hw = (base * std::abs(obj->getScaleX())) / 2.f;
            float hh = (base * std::abs(obj->getScaleY())) / 2.f;
            auto pos = obj->getPosition();

            CCPoint outer[4] = {
                {pos.x - hw, pos.y - hh},
                {pos.x - hw, pos.y + hh},
                {pos.x + hw, pos.y + hh},
                {pos.x + hw, pos.y - hh}
            };
            m_debugDrawNode->drawPolygon(outer, 4, {1.f, 0.f, 0.f, 0.15f}, 0.75f, {1.f, 0.f, 0.f, 1.f});

            float ihw = hw * 0.3f;
            float ihh = hh * 0.3f;
            CCPoint inner[4] = {
                {pos.x - ihw, pos.y - ihh},
                {pos.x - ihw, pos.y + ihh},
                {pos.x + ihw, pos.y + ihh},
                {pos.x + ihw, pos.y - ihh}
            };
            m_debugDrawNode->drawPolygon(inner, 4, {0.f, 0.4f, 1.f, 0.25f}, 0.75f, {0.f, 0.5f, 1.f, 1.f});
        }
    }
};

void IconCustomizerPopup::syncUI() {
    applyIconStyle(m_preview, m_cfg);
    m_preview->setScale(m_cfg.isMini ? 0.72f : 1.2f);

    if (m_gameLayer) {
        auto* syncLayer = static_cast<IconSyncBaseLayer*>(m_gameLayer);
        syncLayer->m_fields->m_configs[m_targetUID] = m_cfg;
        syncLayer->m_fields->m_dirty = true;
        syncLayer->m_fields->m_forceRefresh = true;
    }
}

class $modify(PlaceIconEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        if (m_createButtonBars && m_createButtonBars->count() > 5) {
            if (auto* orbsBar = typeinfo_cast<EditButtonBar*>(m_createButtonBars->objectAtIndex(5))) {
                auto preview = SimplePlayer::create(GameManager::sharedState()->getPlayerFrame());
                preview->setScale(0.75f);

                auto btnSpr = ButtonSprite::create(preview, 32, true, 32, "GJ_button_01.png", 1.f);
                auto btn = CCMenuItemSpriteExtra::create(
                    btnSpr, this, menu_selector(PlaceIconEditorUI::onPlaceCustomIcon)
                );

                if (orbsBar->m_buttonArray) {
                    orbsBar->m_buttonArray->addObject(btn);
                    orbsBar->reloadItems(
                        GameManager::sharedState()->getIntGameVariable("0049"),
                        GameManager::sharedState()->getIntGameVariable("0050")
                    );
                }
            }
        }
        return true;
    }

    void onPlaceCustomIcon(CCObject*) {
        if (!m_editorLayer || !m_editorLayer->m_level) return;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto rawCenter = m_editorLayer->m_objectLayer->convertToNodeSpace(winSize / 2.f);

        CCPoint snapped = {
            std::floor(rawCenter.x / 30.f) * 30.f + 15.f,
            std::floor(rawCenter.y / 30.f) * 30.f + 15.f
        };

        auto* obj = m_editorLayer->createObject(ANCHOR_OBJ_ID, snapped, true);
        if (!obj) return;

        obj->m_isNoTouch = true;

        auto gm = GameManager::sharedState();
        PlacedIconConfig cfg;
        cfg.iconID = gm->getPlayerFrame();
        cfg.primaryColor = gm->getPlayerColor();
        cfg.secondaryColor = gm->getPlayerColor2();
        cfg.glowColor = gm->getPlayerGlowColor();
        cfg.hasGlow = gm->getPlayerGlow();

        auto* syncLayer = static_cast<IconSyncBaseLayer*>(static_cast<GJBaseGameLayer*>(m_editorLayer));
        syncLayer->ensureLoaded();
        syncLayer->m_fields->m_configs[obj->m_uniqueID] = cfg;
        syncLayer->m_fields->m_coordKeys[obj->m_uniqueID] = getCoordKey(obj);
        syncLayer->m_fields->m_dirty = true;

        this->selectObject(obj, true);
        this->updateButtons();
    }

    void editObject(CCObject* sender) {
        if (m_selectedObject && m_selectedObject->m_objectID == ANCHOR_OBJ_ID &&
            m_editorLayer && m_editorLayer->m_level) {
            auto* syncLayer = static_cast<IconSyncBaseLayer*>(static_cast<GJBaseGameLayer*>(m_editorLayer));
            syncLayer->ensureLoaded();

            int uid = m_selectedObject->m_uniqueID;
            auto it = syncLayer->m_fields->m_configs.find(uid);
            if (it != syncLayer->m_fields->m_configs.end()) {
                auto* popup = IconCustomizerPopup::create(m_editorLayer, uid, it->second);
                if (popup) popup->show();
                return;
            }
        }
        EditorUI::editObject(sender);
    }
};
