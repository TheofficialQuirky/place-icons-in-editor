#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <unordered_map>
#include <unordered_set>

using namespace geode::prelude;

static constexpr int ANCHOR_OBJ_ID = 1751;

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

static constexpr const char* MODE_NAMES[] = {
    "Cube", "Ship", "Ball", "UFO", "Wave", "Robot", "Spider", "Swing"
};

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

    SimplePlayer* m_preview = nullptr;
    CCLabelBMFont* m_modeLabel = nullptr;
    CCLabelBMFont* m_idLabel = nullptr;
    CCLabelBMFont* m_col1Label = nullptr;
    CCLabelBMFont* m_col2Label = nullptr;
    CCLabelBMFont* m_glowLabel = nullptr;
    CCMenuItemToggler* m_glowToggle = nullptr;

    void addRow(const char* name, float y, int tag, CCLabelBMFont*& labelOut) {
        auto size = m_mainLayer->getContentSize();

        auto title = CCLabelBMFont::create(name, "goldFont.fnt");
        title->setScale(0.55f);
        title->setAnchorPoint({0.f, 0.5f});
        title->setPosition({32.f, y});
        m_mainLayer->addChild(title);

        auto menu = CCMenu::create();
        menu->setPosition({size.width - 95.f, y});
        m_mainLayer->addChild(menu);

        auto leftSpr = CCSprite::createWithSpriteFrameName("edit_leftBtn_001.png");
        leftSpr->setScale(0.8f);
        auto leftBtn = CCMenuItemSpriteExtra::create(leftSpr, this, menu_selector(IconCustomizerPopup::onStep));
        leftBtn->setTag(-tag);
        leftBtn->setPosition({-55.f, 0.f});
        menu->addChild(leftBtn);

        labelOut = CCLabelBMFont::create("", "bigFont.fnt");
        labelOut->setScale(0.45f);
        labelOut->setPosition({0.f, 0.f});
        menu->addChild(labelOut);

        auto rightSpr = CCSprite::createWithSpriteFrameName("edit_rightBtn_001.png");
        rightSpr->setScale(0.8f);
        auto rightBtn = CCMenuItemSpriteExtra::create(rightSpr, this, menu_selector(IconCustomizerPopup::onStep));
        rightBtn->setTag(tag);
        rightBtn->setPosition({55.f, 0.f});
        menu->addChild(rightBtn);
    }

    bool init(GJBaseGameLayer* gameLayer, int uid, PlacedIconConfig cfg) {
        if (!Popup::init(360.f, 250.f)) return false;

        m_gameLayer = gameLayer;
        m_targetUID = uid;
        m_cfg = cfg;
        this->setTitle("Customize Placed Icon");

        auto size = m_mainLayer->getContentSize();
        m_preview = SimplePlayer::create(1);
        m_preview->setPosition({size.width / 2.f, size.height - 58.f});
        m_mainLayer->addChild(m_preview);

        this->addRow("Gamemode:", 152.f, 1, m_modeLabel);
        this->addRow("Icon ID:", 128.f, 2, m_idLabel);
        this->addRow("Color 1:", 104.f, 3, m_col1Label);
        this->addRow("Color 2:", 80.f, 4, m_col2Label);
        this->addRow("Glow Color:", 56.f, 5, m_glowLabel);

        auto bottomMenu = CCMenu::create();
        bottomMenu->setPosition({size.width / 2.f, 24.f});
        m_mainLayer->addChild(bottomMenu);

        m_glowToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(IconCustomizerPopup::onToggleGlow), 0.65f
        );
        m_glowToggle->toggle(m_cfg.hasGlow);
        m_glowToggle->setPosition({-125.f, 0.f});
        bottomMenu->addChild(m_glowToggle);

        auto glowText = CCLabelBMFont::create("Glow", "bigFont.fnt");
        glowText->setScale(0.4f);
        glowText->setPosition({-92.f, 0.f});
        bottomMenu->addChild(glowText);

        auto miniToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(IconCustomizerPopup::onToggleMini), 0.65f
        );
        miniToggle->toggle(m_cfg.isMini);
        miniToggle->setPosition({-45.f, 0.f});
        bottomMenu->addChild(miniToggle);

        auto miniText = CCLabelBMFont::create("Mini", "bigFont.fnt");
        miniText->setScale(0.4f);
        miniText->setPosition({-15.f, 0.f});
        bottomMenu->addChild(miniText);

        auto copySpr = ButtonSprite::create("Use My Icon", "goldFont.fnt", "GJ_button_04.png", 0.65f);
        auto copyBtn = CCMenuItemSpriteExtra::create(copySpr, this, menu_selector(IconCustomizerPopup::onUseMyIcon));
        copyBtn->setPosition({85.f, 0.f});
        bottomMenu->addChild(copyBtn);

        this->syncUI();
        return true;
    }

    void onStep(CCObject* sender) {
        int tag = sender->getTag();
        int step = tag > 0 ? 1 : -1;
        switch (std::abs(tag)) {
            case 1: m_cfg.gamemode = (m_cfg.gamemode + step + 8) % 8; break;
            case 2: m_cfg.iconID = std::max(1, m_cfg.iconID + step); break;
            case 3: m_cfg.primaryColor = (m_cfg.primaryColor + step + 107) % 107; break;
            case 4: m_cfg.secondaryColor = (m_cfg.secondaryColor + step + 107) % 107; break;
            case 5: m_cfg.glowColor = (m_cfg.glowColor + step + 107) % 107; break;
        }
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

        m_glowToggle->toggle(m_cfg.hasGlow);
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
            if (!obj || obj->m_objectID != ANCHOR_OBJ_ID) continue;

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

            auto const& cfg = cfgIt->second;
            auto& sprite = m_fields->m_sprites[uid];
            if (!sprite || m_fields->m_forceRefresh) {
                if (sprite) sprite->removeFromParent();
                auto sp = SimplePlayer::create(cfg.iconID);
                applyIconStyle(sp, cfg);
                m_objectLayer->addChild(sp, obj->getZOrder() + 1);
                sprite = sp;
            }

            obj->setOpacity(0);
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
                if (it->second) it->second->removeFromParent();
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
            if (!obj || obj->m_objectID != ANCHOR_OBJ_ID) continue;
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
    int mode = std::clamp(m_cfg.gamemode, 0, 7);
    m_modeLabel->setString(MODE_NAMES[mode]);
    m_idLabel->setString(std::to_string(m_cfg.iconID).c_str());
    m_col1Label->setString(std::to_string(m_cfg.primaryColor).c_str());
    m_col2Label->setString(std::to_string(m_cfg.secondaryColor).c_str());
    m_glowLabel->setString(std::to_string(m_cfg.glowColor).c_str());

    applyIconStyle(m_preview, m_cfg);
    m_preview->setScale(m_cfg.isMini ? 0.72f : 1.2f);

    if (m_gameLayer) {
        auto* syncLayer = reinterpret_cast<IconSyncBaseLayer*>(m_gameLayer);
        syncLayer->m_fields->m_configs[m_targetUID] = m_cfg;
        syncLayer->m_fields->m_dirty = true;
        syncLayer->m_fields->m_forceRefresh = true;
    }
}

class $modify(PlaceIconEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        if (m_createButtonBars && m_createButtonBars->count() > 8) {
            if (auto* orbsBar = typeinfo_cast<EditButtonBar*>(m_createButtonBars->objectAtIndex(8))) {
                auto preview = SimplePlayer::create(GameManager::sharedState()->getPlayerFrame());
                preview->setScale(0.75f);

                auto btn = this->getCreateBtn(ANCHOR_OBJ_ID, 4);
                if (auto* btnSpr = btn->getNormalImage()) {
                    btnSpr->removeAllChildren();
                    preview->setPosition(btnSpr->getContentSize() / 2.f);
                    btnSpr->addChild(preview);
                }

                btn->setTarget(this, menu_selector(PlaceIconEditorUI::onPlaceCustomIcon));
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
        auto center = m_editorLayer->m_objectLayer->convertToNodeSpace(winSize / 2.f);
        auto* obj = m_editorLayer->createObject(ANCHOR_OBJ_ID, center, true);
        if (!obj) return;

        auto gm = GameManager::sharedState();
        PlacedIconConfig cfg;
        cfg.iconID = gm->getPlayerFrame();
        cfg.primaryColor = gm->getPlayerColor();
        cfg.secondaryColor = gm->getPlayerColor2();
        cfg.glowColor = gm->getPlayerGlowColor();
        cfg.hasGlow = gm->getPlayerGlow();

        auto* syncLayer = reinterpret_cast<IconSyncBaseLayer*>(static_cast<GJBaseGameLayer*>(m_editorLayer));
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
            auto* syncLayer = reinterpret_cast<IconSyncBaseLayer*>(static_cast<GJBaseGameLayer*>(m_editorLayer));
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
