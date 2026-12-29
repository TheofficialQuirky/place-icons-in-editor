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
        std::unordered_set<int> m_pendingDeletes;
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
    bool hasIconAtPosition(CCPoint pos, int ignoreUID = -1) {
        int tx = static_cast<int>(std::round(pos.x * 10.f));
        int ty = static_cast<int>(std::round(pos.y * 10.f));
        auto matches = [&](GameObject* obj) {
            return obj && obj->m_uniqueID != ignoreUID && obj->getParent() &&
                static_cast<int>(std::round(obj->getPositionX() * 10.f)) == tx &&
                static_cast<int>(std::round(obj->getPositionY() * 10.f)) == ty;
        };
        for (auto const& [uid, item] : m_fields->m_icons) {
            if (matches(item.anchor)) return true;
        }
        if (m_objects) {
            for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
                if (obj && obj->m_objectID == ANCHOR_OBJ_ID && matches(obj)) return true;
            }
        }
        return false;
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
            float base = isWave ? (item.cfg.isMini ? 6.f : 10.f) : (item.cfg.isMini ? 18.f : 30.f);
            float hw = (base * std::abs(item.anchor->getScaleX())) / 2.f;
            float hh = (base * std::abs(item.anchor->getScaleY())) / 2.f;
            auto pos = item.anchor->getPosition();
            CCPoint outer[4] = {{pos.x - hw, pos.y - hh}, {pos.x - hw, pos.y + hh}, {pos.x + hw, pos.y + hh}, {pos.x + hw, pos.y - hh}};
            m_debugDrawNode->drawPolygon(outer, 4, {1.f, 0.f, 0.f, 0.15f}, 0.75f, {1.f, 0.f, 0.f, 1.f});
            if (!isWave) {
                CCPoint inner[4] = {{pos.x - hw * 0.3f, pos.y - hh * 0.3f}, {pos.x - hw * 0.3f, pos.y + hh * 0.3f}, {pos.x + hw * 0.3f, pos.y + hh * 0.3f}, {pos.x + hw * 0.3f, pos.y - hh * 0.3f}};
                m_debugDrawNode->drawPolygon(inner, 4, {0.f, 0.4f, 1.f, 0.25f}, 0.75f, {0.f, 0.5f, 1.f, 1.f});
            }
        }
    }
};
class $modify(HideAnchorGameObject, GameObject) {
    IconSyncLayer* trackedSync() {
        if (m_objectID != ANCHOR_OBJ_ID) return nullptr;
        auto* base = static_cast<IconSyncLayer*>(GJBaseGameLayer::get());
        if (!base) return nullptr;
        auto& f = base->m_fields;
        return (f->m_icons.contains(m_uniqueID) || f->m_pendingDeletes.contains(m_uniqueID)) ? base : nullptr;
    }
    void selectObject(ccColor3B color) {
        GameObject::selectObject(color);
        if (auto* sync = this->trackedSync()) sync->hideAnchor(this);
    }
    void setVisible(bool visible) {
        if (visible && this->trackedSync()) {
            GameObject::setVisible(false);
            return;
        }
        GameObject::setVisible(visible);
    }
    void setRotationX(float rotationX) {
        GameObject::setRotationX(rotationX);
        if (auto* sync = this->trackedSync()) {
            if (auto it = sync->m_fields->m_icons.find(m_uniqueID); it != sync->m_fields->m_icons.end() && it->second.sprite) {
                it->second.sprite->setRotation(rotationX);
            }
        }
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
class $modify(PlaceIconEditorLayer, LevelEditorLayer) {
    bool init(GJGameLevel* level, bool noUI) {
        s_pendingPasteCfg = std::nullopt;
        if (!LevelEditorLayer::init(level, noUI)) return false;
        static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(this))->loadSavedIconsForLevel();
        return true;
    }
    void addSpecial(GameObject* obj) {
        LevelEditorLayer::addSpecial(obj);
        if (!obj || obj->m_objectID != ANCHOR_OBJ_ID) return;
        auto* sync = static_cast<IconSyncLayer*>(static_cast<GJBaseGameLayer*>(this));
        if (sync->m_fields->m_pendingDeletes.contains(obj->m_uniqueID)) {
            sync->hideAnchor(obj);
            return;
        }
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
            sync->m_fields->m_pendingDeletes.erase(obj->m_uniqueID);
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
        bool isCustom = (objectID == CUSTOM_BTN_ID);
        auto* obj = EditorUI::createObject(isCustom ? ANCHOR_OBJ_ID : objectID, position);
        if (obj && isCustom && m_editorLayer) {
            auto* sync = this->syncLayer();
            sync->hideAnchor(obj);
            if (sync->hasIconAtPosition(obj->getPosition(), obj->m_uniqueID)) {
                sync->m_fields->m_pendingDeletes.insert(obj->m_uniqueID);
                Ref<LevelEditorLayer> layer = m_editorLayer;
                Ref<GameObject> dup = obj;
                Loader::get()->queueInMainThread([layer, dup]() {
                    if (layer && dup && dup->getParent()) layer->removeObject(dup, true);
                });
                return obj;
            }
            sync->attachIcon(obj, PlacedIconConfig{});
            sync->saveAllIcons();
        }
        return obj;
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
        if (pasted && m_editorLayer) this->syncLayer()->saveAllIcons();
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
