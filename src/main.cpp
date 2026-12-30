#include "IconCustomizerPopup.hpp"
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/GameObject.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
using namespace geode::prelude;
struct TrackedIcon {
    Ref<GameObject> anchor;
    Ref<SimplePlayer> sprite;
    PlacedIconConfig cfg;
};
class $modify(IconSyncLayer, GJBaseGameLayer) {
    struct Fields {
        std::unordered_map<int, TrackedIcon> m_icons;
        std::unordered_map<int, PlacedIconConfig> m_history;
        LevelIconMap m_savedCache;
    };
    void hideAnchor(GameObject* obj) {
        obj->m_isNoTouch = true;
        obj->m_isHide = true;
        obj->setOpacity(0);
        obj->setVisible(false);
        if (auto* textObj = typeinfo_cast<TextGameObject*>(obj)) textObj->updateTextObject("", false);
        if (obj->m_colorSprite) {
            obj->m_colorSprite->setOpacity(0);
            obj->m_colorSprite->setVisible(false);
        }
    }
    void setPlayerOpacity(SimplePlayer* sp, GLubyte alpha) {
        if (!sp) return;
        sp->setOpacity(alpha);
        for (auto* part : {sp->m_firstLayer, sp->m_secondLayer, sp->m_detailSprite, sp->m_outlineSprite, sp->m_birdDome}) {
            if (part) part->setOpacity(alpha);
        }
    }
    void syncSpriteTransform(TrackedIcon& item) {
        if (!item.anchor || !item.sprite) return;
        GLubyte anchorAlpha = item.anchor->getOpacity();
        this->hideAnchor(item.anchor);
        int desiredZ = item.anchor->getZOrder() + 1;
        if (static_cast<int>(item.anchor->m_zLayer) >= static_cast<int>(ZLayer::T1) && m_player1) {
            desiredZ = std::max(desiredZ, m_player1->getZOrder() + 10);
        }
        if (item.sprite->getZOrder() != desiredZ) item.sprite->setZOrder(desiredZ);
        float mult = item.cfg.isMini ? 0.6f : 1.0f;
        item.sprite->setPosition(item.anchor->getPosition());
        item.sprite->setRotation(item.anchor->getRotationX());
        item.sprite->setScaleX(item.anchor->getScaleX() * mult * (item.anchor->isFlipX() ? -1.f : 1.f));
        item.sprite->setScaleY(item.anchor->getScaleY() * mult * (item.anchor->isFlipY() ? -1.f : 1.f));
        item.sprite->setVisible(!item.anchor->m_isGroupDisabled);
        GLubyte targetAlpha = m_isEditor ? 255 : anchorAlpha;
        if (m_isEditor) {
            int curLayer = static_cast<LevelEditorLayer*>(static_cast<GJBaseGameLayer*>(this))->m_currentLayer;
            if (curLayer != -1 && item.anchor->m_editorLayer != curLayer &&
                (item.anchor->m_editorLayer2 == 0 || item.anchor->m_editorLayer2 != curLayer)) {
                targetAlpha = 60;
            }
        }
        this->setPlayerOpacity(item.sprite, targetAlpha);
    }
    void syncAllTracked() {
        for (auto& [uid, item] : m_fields->m_icons) this->syncSpriteTransform(item);
    }
    void attachIcon(GameObject* obj, PlacedIconConfig const& cfg) {
        if (!obj || !m_objectLayer) return;
        this->hideAnchor(obj);
        auto& item = m_fields->m_icons[obj->m_uniqueID];
        item.anchor = obj;
        item.cfg = cfg;
        m_fields->m_history[obj->m_uniqueID] = cfg;
        if (!item.sprite) {
            item.sprite = SimplePlayer::create(cfg.iconID);
            m_objectLayer->addChild(item.sprite, obj->getZOrder() + 1);
        }
        applyIconStyle(item.sprite, cfg);
        this->syncSpriteTransform(item);
    }
    void detachIcon(int uid) {
        auto it = m_fields->m_icons.find(uid);
        if (it == m_fields->m_icons.end()) return;
        m_fields->m_history[uid] = it->second.cfg;
        if (it->second.sprite && it->second.sprite->getParent()) it->second.sprite->removeFromParent();
        m_fields->m_icons.erase(it);
    }
    void loadSavedIconsForLevel() {
        if (!m_objects || !m_level) return;
        m_fields->m_savedCache = Mod::get()->getSavedValue<LevelIconMap>(getLevelKey(m_level), LevelIconMap{});
        if (m_fields->m_savedCache.empty()) return;
        for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
            if (obj && obj->m_objectID == ANCHOR_OBJ_ID) {
                if (auto it = m_fields->m_savedCache.find(getCoordKey(obj)); it != m_fields->m_savedCache.end()) {
                    this->attachIcon(obj, it->second);
                }
            }
        }
    }
    void saveAllIcons() {
        if (!m_level) return;
        LevelIconMap out;
        for (auto const& [uid, item] : m_fields->m_icons) {
            if (item.anchor && item.anchor->getParent()) out[getCoordKey(item.anchor)] = item.cfg;
        }
        m_fields->m_savedCache = out;
        Mod::get()->setSavedValue(getLevelKey(m_level), out);
    }
    void update(float dt) {
        GJBaseGameLayer::update(dt);
        this->syncAllTracked();
    }
    void updateDebugDraw() {
        GJBaseGameLayer::updateDebugDraw();
        if (!m_isEditor || !m_debugDrawNode || !GameManager::sharedState()->getGameVariable("0045")) return;
        for (auto const& [uid, item] : m_fields->m_icons) {
            if (!item.anchor || !item.anchor->getParent()) continue;
            bool isWave = (item.cfg.gamemode == 4);
            float outerBase = isWave ? (item.cfg.isMini ? 5.1f : 8.5f) : (item.cfg.isMini ? 18.f : 30.f);
            float innerBase = isWave ? (item.cfg.isMini ? 1.32f : 2.2f) : (item.cfg.isMini ? 5.4f : 9.f);
            float hw = (outerBase * std::abs(item.anchor->getScaleX())) / 2.f;
            float hh = (outerBase * std::abs(item.anchor->getScaleY())) / 2.f;
            float ihw = (innerBase * std::abs(item.anchor->getScaleX())) / 2.f;
            float ihh = (innerBase * std::abs(item.anchor->getScaleY())) / 2.f;
            auto pos = item.anchor->getPosition();
            float rad = -CC_DEGREES_TO_RADIANS(item.anchor->getRotationX());
            float c = std::cos(rad);
            float s = std::sin(rad);
            auto rot = [&](float dx, float dy) -> CCPoint {
                return {pos.x + dx * c - dy * s, pos.y + dx * s + dy * c};
            };
            CCPoint outer[4] = {rot(-hw, -hh), rot(-hw, hh), rot(hw, hh), rot(hw, -hh)};
            m_debugDrawNode->drawPolygon(outer, 4, {0.f, 0.f, 0.f, 0.f}, 0.55f, {0.85f, 0.f, 0.f, 1.f});
            CCPoint inner[4] = {rot(-ihw, -ihh), rot(-ihw, ihh), rot(ihw, ihh), rot(ihw, -ihh)};
            m_debugDrawNode->drawPolygon(inner, 4, {0.f, 0.f, 0.f, 0.f}, 0.55f, {0.f, 0.f, 0.9f, 1.f});
        }
    }
};
class $modify(HideAnchorGameObject, GameObject) {
    IconSyncLayer* trackedSync() {
        if (m_objectID != ANCHOR_OBJ_ID) return nullptr;
        auto* base = static_cast<IconSyncLayer*>(GJBaseGameLayer::get());
        return (base && base->m_fields->m_icons.contains(m_uniqueID)) ? base : nullptr;
    }
    void selectObject(ccColor3B color) {
        GameObject::selectObject(color);
        if (m_objectID == ANCHOR_OBJ_ID) {
            if (auto* base = static_cast<IconSyncLayer*>(GJBaseGameLayer::get())) {
                if (base->m_fields->m_icons.contains(m_uniqueID)) base->hideAnchor(this);
            }
        }
    }
    void setVisible(bool visible) {
        if (visible && this->trackedSync()) {
            GameObject::setVisible(false);
            return;
        }
        GameObject::setVisible(visible);
    }
    void setRotation(float rotation) {
        GameObject::setRotation(rotation);
        if (auto* sync = this->trackedSync()) sync->syncSpriteTransform(sync->m_fields->m_icons[m_uniqueID]);
    }
    void setRotationX(float rotationX) {
        GameObject::setRotationX(rotationX);
        if (auto* sync = this->trackedSync()) sync->syncSpriteTransform(sync->m_fields->m_icons[m_uniqueID]);
    }
    void setScaleX(float scaleX) {
        GameObject::setScaleX(scaleX);
        if (auto* sync = this->trackedSync()) sync->syncSpriteTransform(sync->m_fields->m_icons[m_uniqueID]);
    }
    void setScaleY(float scaleY) {
        GameObject::setScaleY(scaleY);
        if (auto* sync = this->trackedSync()) sync->syncSpriteTransform(sync->m_fields->m_icons[m_uniqueID]);
    }
    void setFlipX(bool flipX) {
        GameObject::setFlipX(flipX);
        if (auto* sync = this->trackedSync()) sync->syncSpriteTransform(sync->m_fields->m_icons[m_uniqueID]);
    }
    void setFlipY(bool flipY) {
        GameObject::setFlipY(flipY);
        if (auto* sync = this->trackedSync()) sync->syncSpriteTransform(sync->m_fields->m_icons[m_uniqueID]);
    }
};
class $modify(PlaceIconPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(this))->loadSavedIconsForLevel();
        return true;
    }
};
static std::optional<PlacedIconConfig> s_pendingPasteCfg = std::nullopt;
static bool s_placingCustomIcon = false;
class $modify(PlaceIconEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        s_pendingPasteCfg = std::nullopt;
        s_placingCustomIcon = false;
        if (!LevelEditorLayer::init(level, noUI)) return false;
        static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(this))->loadSavedIconsForLevel();
        return true;
    }
    void updateVisibility(float dt) {
        LevelEditorLayer::updateVisibility(dt);
        static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(this))->syncAllTracked();
    }
    void onStopPlaytest() {
        LevelEditorLayer::onStopPlaytest();
        static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(this))->syncAllTracked();
    }
    void addSpecial(GameObject* obj) {
        LevelEditorLayer::addSpecial(obj);
        if (!obj || obj->m_objectID != ANCHOR_OBJ_ID) return;
        auto* sync = static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(this));
        if (s_pendingPasteCfg.has_value()) {
            sync->attachIcon(obj, *s_pendingPasteCfg);
        } else if (auto histIt = sync->m_fields->m_history.find(obj->m_uniqueID); histIt != sync->m_fields->m_history.end()) {
            sync->attachIcon(obj, histIt->second);
            sync->saveAllIcons();
        } else if (auto savedIt = sync->m_fields->m_savedCache.find(getCoordKey(obj)); savedIt != sync->m_fields->m_savedCache.end()) {
            sync->attachIcon(obj, savedIt->second);
            sync->saveAllIcons();
        }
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
    IconSyncLayer* syncLayer() {
        return static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(m_editorLayer));
    }
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;
        if (m_createButtonBars && m_createButtonBars->count() > 5) {
            if (auto* orbsBar = typeinfo_cast<EditButtonBar*>(m_createButtonBars->objectAtIndex(5))) {
                auto* btn = this->getCreateBtn(ANCHOR_OBJ_ID, 4);
                btn->m_objectID = CUSTOM_BTN_ID;
                btn->setTag(CUSTOM_BTN_ID);
                if (auto* btnSpr = typeinfo_cast<ButtonSprite*>(btn->getNormalImage())) {
                    if (btnSpr->m_subSprite) btnSpr->m_subSprite->setVisible(false);
                    auto preview = SimplePlayer::create(1);
                    applyIconStyle(preview, PlacedIconConfig{});
                    preview->setScale(0.75f);
                    preview->setPosition(btnSpr->getContentSize() / 2.f);
                    btnSpr->addChild(preview);
                }
                if (orbsBar->m_buttonArray) {
                    orbsBar->m_buttonArray->addObject(btn);
                    orbsBar->reloadItems(
                        GameManager::sharedState()->getIntGameVariable("0049"),
                        GameManager::sharedState()->getIntGameVariable("0050")
                    );
                    if (orbsBar->m_scrollLayer) orbsBar->m_scrollLayer->moveToPage(0);
                }
            }
        }
        return true;
    }
    void update(float dt) {
        EditorUI::update(dt);
        if (m_editorLayer) this->syncLayer()->syncAllTracked();
    }
    GameObject* createObject(int objectID, CCPoint position) {
        bool isCustom = (objectID == CUSTOM_BTN_ID) || s_placingCustomIcon;
        auto* obj = EditorUI::createObject(isCustom ? ANCHOR_OBJ_ID : objectID, position);
        if (obj && isCustom && m_editorLayer) {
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
            if (auto it = sync->m_fields->m_icons.find(obj->m_uniqueID); it != sync->m_fields->m_icons.end()) {
                sync->syncSpriteTransform(it->second);
                sync->saveAllIcons();
            }
        }
    }
    void ccTouchMoved(CCTouch* touch, CCEvent* event) {
        bool wasCustom = (m_selectedObjectIndex == CUSTOM_BTN_ID);
        s_placingCustomIcon = wasCustom;
        if (wasCustom) m_selectedObjectIndex = ANCHOR_OBJ_ID;
        EditorUI::ccTouchMoved(touch, event);
        s_placingCustomIcon = false;
        if (wasCustom && m_selectedObjectIndex == ANCHOR_OBJ_ID) m_selectedObjectIndex = CUSTOM_BTN_ID;
    }
    void ccTouchEnded(CCTouch* touch, CCEvent* event) {
        EditorUI::ccTouchEnded(touch, event);
        if (m_editorLayer) {
            auto* sync = this->syncLayer();
            sync->syncAllTracked();
            sync->saveAllIcons();
        }
    }
    CCArray* pasteObjects(std::string str, bool keepGroups, bool keepColor) {
        if (m_editorLayer) {
            auto* sync = this->syncLayer();
            auto tryCapture = [&](GameObject* obj) {
                if (!obj || obj->m_objectID != ANCHOR_OBJ_ID) return false;
                if (auto it = sync->m_fields->m_icons.find(obj->m_uniqueID); it != sync->m_fields->m_icons.end()) {
                    s_pendingPasteCfg = it->second.cfg;
                    return true;
                }
                return false;
            };
            if (!tryCapture(m_selectedObject) && m_selectedObjects) {
                for (auto* sel : CCArrayExt<GameObject*>(m_selectedObjects)) {
                    if (tryCapture(sel)) break;
                }
            }
        }
        auto* pasted = EditorUI::pasteObjects(str, keepGroups, keepColor);
        s_pendingPasteCfg = std::nullopt;
        if (pasted && m_editorLayer) {
            auto* sync = this->syncLayer();
            for (auto* obj : CCArrayExt<GameObject*>(pasted)) {
                if (obj && obj->m_objectID == ANCHOR_OBJ_ID && sync->m_fields->m_icons.contains(obj->m_uniqueID)) {
                    sync->hideAnchor(obj);
                }
            }
            sync->saveAllIcons();
        }
        return pasted;
    }
    void undoLastAction(CCObject* sender) {
        EditorUI::undoLastAction(sender);
        if (m_editorLayer) {
            auto* sync = this->syncLayer();
            sync->syncAllTracked();
            sync->saveAllIcons();
        }
    }
    void editObject(CCObject* sender) {
        if (m_selectedObject && m_selectedObject->m_objectID == ANCHOR_OBJ_ID && m_editorLayer) {
            auto* sync = this->syncLayer();
            if (auto it = sync->m_fields->m_icons.find(m_selectedObject->m_uniqueID); it != sync->m_fields->m_icons.end()) {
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
