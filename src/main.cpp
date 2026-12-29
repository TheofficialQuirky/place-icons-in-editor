#include "IconCustomizerPopup.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
struct TrackedIcon {
    Ref<GameObject> anchor;
    Ref<SimplePlayer> sprite;
    PlacedIconConfig cfg;
};
class $modify(IconSyncLayer, GJBaseGameLayer) {
    struct Fields {
        std::unordered_map<int, TrackedIcon> m_icons;
    };
    void hideAnchor(GameObject* obj) {
        obj->m_isNoTouch = true;
        obj->m_isHide = true;
        obj->setOpacity(0);
        if (auto frame = CCSpriteFrameCache::sharedSpriteFrameCache()->spriteFrameByName("emptyFrame.png")) {
            obj->setDisplayFrame(frame);
        }
    }
    void syncSpriteTransform(TrackedIcon& item) {
        if (!item.anchor || !item.sprite) return;
        float mult = item.cfg.isMini ? 0.6f : 1.0f;
        item.sprite->setPosition(item.anchor->getPosition());
        item.sprite->setRotation(item.anchor->getRotation());
        item.sprite->setScaleX(item.anchor->getScaleX() * mult * (item.anchor->isFlipX() ? -1.f : 1.f));
        item.sprite->setScaleY(item.anchor->getScaleY() * mult * (item.anchor->isFlipY() ? -1.f : 1.f));
        item.sprite->setVisible(true);
    }
    void attachIcon(GameObject* obj, PlacedIconConfig const& cfg) {
        if (!obj || !m_objectLayer) return;
        this->hideAnchor(obj);
        auto& item = m_fields->m_icons[obj->m_uniqueID];
        item.anchor = obj;
        item.cfg = cfg;
        if (!item.sprite) {
            auto sp = SimplePlayer::create(cfg.iconID);
            m_objectLayer->addChild(sp, obj->getZOrder() + 1);
            item.sprite = sp;
        }
        applyIconStyle(item.sprite, cfg);
        this->syncSpriteTransform(item);
    }
    void detachIcon(int uid) {
        auto it = m_fields->m_icons.find(uid);
        if (it == m_fields->m_icons.end()) return;
        if (it->second.sprite && it->second.sprite->getParent()) {
            it->second.sprite->removeFromParent();
        }
        m_fields->m_icons.erase(it);
    }
    void loadSavedIconsForLevel() {
        if (!m_objects || !m_level) return;
        auto saved = Mod::get()->getSavedValue<LevelIconMap>(getLevelKey(m_level), LevelIconMap{});
        if (saved.empty()) return;
        for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
            if (!obj || obj->m_objectID != ANCHOR_OBJ_ID) continue;
            auto it = saved.find(getCoordKey(obj));
            if (it != saved.end()) {
                this->attachIcon(obj, it->second);
            }
        }
    }
    void saveAllIcons() {
        if (!m_level) return;
        LevelIconMap out;
        for (auto const& [uid, item] : m_fields->m_icons) {
            if (item.anchor && item.anchor->getParent()) {
                out[getCoordKey(item.anchor)] = item.cfg;
            }
        }
        Mod::get()->setSavedValue(getLevelKey(m_level), out);
    }
    void update(float dt) {
        GJBaseGameLayer::update(dt);
        for (auto& [uid, item] : m_fields->m_icons) {
            this->syncSpriteTransform(item);
        }
    }
    void updateDebugDraw() {
        GJBaseGameLayer::updateDebugDraw();
        if (!m_isEditor || !m_debugDrawNode) return;
        if (!GameManager::sharedState()->getGameVariable("0045")) return;
        for (auto const& [uid, item] : m_fields->m_icons) {
            if (!item.anchor || !item.anchor->getParent()) continue;
            float base = item.cfg.isMini ? 18.f : 30.f;
            float hw = (base * std::abs(item.anchor->getScaleX())) / 2.f;
            float hh = (base * std::abs(item.anchor->getScaleY())) / 2.f;
            auto pos = item.anchor->getPosition();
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
class $modify(PlaceIconPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(this))->loadSavedIconsForLevel();
        return true;
    }
};
class $modify(PlaceIconEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        if (!LevelEditorLayer::init(level, noUI)) return false;
        static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(this))->loadSavedIconsForLevel();
        return true;
    }
    void removeSpecial(GameObject* obj) {
        if (obj && obj->m_objectID == ANCHOR_OBJ_ID) {
            auto* sync = static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(this));
            if (sync->m_fields->m_icons.contains(obj->m_uniqueID)) {
                sync->detachIcon(obj->m_uniqueID);
                sync->saveAllIcons();
            }
        }
        LevelEditorLayer::removeSpecial(obj);
    }
};
class $modify(PlaceIconEditorUI, EditorUI) {
    struct Fields {
        bool m_placingCustomIcon = false;
    };
    IconSyncLayer* syncLayer() {
        return static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(m_editorLayer));
    }
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;
        if (m_createButtonBars && m_createButtonBars->count() > 5) {
            if (auto* orbsBar = typeinfo_cast<EditButtonBar*>(m_createButtonBars->objectAtIndex(5))) {
                auto btn = this->getCreateBtn(ANCHOR_OBJ_ID, 4);
                btn->setTag(ANCHOR_OBJ_ID);
                if (auto* btnSpr = typeinfo_cast<ButtonSprite*>(btn->getNormalImage())) {
                    if (btnSpr->m_subSprite) btnSpr->m_subSprite->setVisible(false);
                    auto preview = SimplePlayer::create(1);
                    applyIconStyle(preview, PlacedIconConfig{});
                    preview->setScale(0.75f);
                    preview->setPosition(btnSpr->getContentSize() / 2.f);
                    btnSpr->addChild(preview);
                }
                btn->setTarget(this, menu_selector(PlaceIconEditorUI::onSelectCustomIconTool));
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
    void onSelectCustomIconTool(CCObject* sender) {
        m_fields->m_placingCustomIcon = true;
        this->onCreateButton(sender);
    }
    void onCreateButton(CCObject* sender) {
        if (sender && sender->getTag() != ANCHOR_OBJ_ID) {
            m_fields->m_placingCustomIcon = false;
        }
        EditorUI::onCreateButton(sender);
    }
    GameObject* createObject(int objectID, CCPoint position) {
        auto* obj = EditorUI::createObject(objectID, position);
        if (obj && objectID == ANCHOR_OBJ_ID && m_fields->m_placingCustomIcon && m_editorLayer) {
            auto* sync = this->syncLayer();
            sync->attachIcon(obj, PlacedIconConfig{});
            sync->saveAllIcons();
        }
        return obj;
    }
    void moveObject(GameObject* obj, CCPoint offset) {
        EditorUI::moveObject(obj, offset);
        if (obj && obj->m_objectID == ANCHOR_OBJ_ID && m_editorLayer) {
            auto* sync = this->syncLayer();
            auto it = sync->m_fields->m_icons.find(obj->m_uniqueID);
            if (it != sync->m_fields->m_icons.end()) {
                sync->syncSpriteTransform(it->second);
                sync->saveAllIcons();
            }
        }
    }
    void transformObject(GameObject* obj, EditCommand command, bool noSnap) {
        EditorUI::transformObject(obj, command, noSnap);
        if (obj && obj->m_objectID == ANCHOR_OBJ_ID && m_editorLayer) {
            auto* sync = this->syncLayer();
            auto it = sync->m_fields->m_icons.find(obj->m_uniqueID);
            if (it != sync->m_fields->m_icons.end()) {
                sync->syncSpriteTransform(it->second);
                sync->saveAllIcons();
            }
        }
    }
    void editObject(CCObject* sender) {
        if (m_selectedObject && m_selectedObject->m_objectID == ANCHOR_OBJ_ID && m_editorLayer) {
            auto* sync = this->syncLayer();
            int uid = m_selectedObject->m_uniqueID;
            auto it = sync->m_fields->m_icons.find(uid);
            if (it != sync->m_fields->m_icons.end()) {
                auto* anchor = m_selectedObject;
                if (auto* popup = IconCustomizerPopup::create(it->second.cfg, [sync, anchor](PlacedIconConfig const& updated) {
                    sync->attachIcon(anchor, updated);
                    sync->saveAllIcons();
                })) {
                    popup->show();
                }
                return;
            }
        }
        EditorUI::editObject(sender);
    }
};
