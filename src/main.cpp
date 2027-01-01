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
    void hideAnchorMesh(GameObject* obj) {
        obj->m_isNoTouch = true;
        obj->setTextureRect({0.f, 0.f, 0.f, 0.f});
        if (obj->m_colorSprite) obj->m_colorSprite->setVisible(false);
    }
    void syncIconVisuals(TrackedIcon& item) {
        if (!item.anchor || !item.sprite) return;
        this->hideAnchorMesh(item.anchor);
        float mult = item.cfg.isMini ? 0.6f : 1.0f;
        item.sprite->setPosition(item.anchor->getContentSize() / 2.f);
        item.sprite->setScale(mult);
        item.sprite->setVisible(!item.anchor->m_isGroupDisabled);
        GLubyte alpha = m_isEditor ? 255 : item.anchor->getOpacity();
        if (m_isEditor) {
            int curLayer = static_cast<LevelEditorLayer*>(static_cast<GJBaseGameLayer*>(this))->m_currentLayer;
            if (curLayer != -1 && item.anchor->m_editorLayer != curLayer &&
                (item.anchor->m_editorLayer2 == 0 || item.anchor->m_editorLayer2 != curLayer)) {
                alpha = 60;
            }
        }
        item.sprite->setOpacity(alpha);
        for (auto* part : {item.sprite->m_firstLayer, item.sprite->m_secondLayer, item.sprite->m_detailSprite, item.sprite->m_outlineSprite, item.sprite->m_birdDome}) {
            if (part) part->setOpacity(alpha);
        }
    }
    void syncAllTracked() {
        std::vector<int> dead;
        for (auto& [uid, item] : m_fields->m_icons) {
            if (!item.anchor || !item.anchor->getParent()) {
                dead.push_back(uid);
                continue;
            }
            this->syncIconVisuals(item);
        }
        for (int uid : dead) m_fields->m_icons.erase(uid);
    }
    void attachIcon(GameObject* obj, PlacedIconConfig const& cfg) {
        if (!obj) return;
        this->hideAnchorMesh(obj);
        auto& item = m_fields->m_icons[obj->m_uniqueID];
        item.anchor = obj;
        item.cfg = cfg;
        m_fields->m_history[obj->m_uniqueID] = cfg;
        if (!item.sprite) {
            item.sprite = SimplePlayer::create(cfg.iconID);
            obj->addChild(item.sprite, 1);
        }
        applyIconStyle(item.sprite, cfg);
        this->syncIconVisuals(item);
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
};
inline IconSyncLayer* getSyncLayer(GJBaseGameLayer* layer) {
    return static_cast<IconSyncLayer*>(layer);
}
class $modify(HideAnchorGameObject, GameObject) {
    void updateMainColor(ccColor3B const& color) {
        GameObject::updateMainColor(color);
        if (m_objectID == ANCHOR_OBJ_ID) {
            if (auto* sync = getSyncLayer(GJBaseGameLayer::get()); sync && sync->m_fields->m_icons.contains(m_uniqueID)) {
                sync->hideAnchorMesh(this);
            }
        }
    }
};
class $modify(PlaceIconPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        getSyncLayer(this)->loadSavedIconsForLevel();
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
        getSyncLayer(this)->loadSavedIconsForLevel();
        return true;
    }
    void updateVisibility(float dt) {
        LevelEditorLayer::updateVisibility(dt);
        getSyncLayer(this)->syncAllTracked();
    }
    void onStopPlaytest() {
        LevelEditorLayer::onStopPlaytest();
        getSyncLayer(this)->syncAllTracked();
    }
    void addSpecial(GameObject* obj) {
        LevelEditorLayer::addSpecial(obj);
        if (!obj || obj->m_objectID != ANCHOR_OBJ_ID) return;
        auto* sync = getSyncLayer(this);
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
            auto* sync = getSyncLayer(this);
            if (sync->m_fields->m_icons.contains(obj->m_uniqueID)) {
                sync->detachIcon(obj->m_uniqueID);
                sync->saveAllIcons();
            }
        }
        LevelEditorLayer::removeSpecial(obj);
    }
};
class $modify(PlaceIconEditorUI, EditorUI) {
    void resyncAndSave() {
        if (!m_editorLayer) return;
        auto* sync = getSyncLayer(m_editorLayer);
        sync->syncAllTracked();
        sync->saveAllIcons();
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
        if (m_editorLayer) getSyncLayer(m_editorLayer)->syncAllTracked();
    }
    void onGroupUp(CCObject* sender) {
        EditorUI::onGroupUp(sender);
        if (m_editorLayer) getSyncLayer(m_editorLayer)->syncAllTracked();
    }
    void onGroupDown(CCObject* sender) {
        EditorUI::onGroupDown(sender);
        if (m_editorLayer) getSyncLayer(m_editorLayer)->syncAllTracked();
    }
    GameObject* createObject(int objectID, CCPoint position) {
        bool isCustom = (objectID == CUSTOM_BTN_ID) || s_placingCustomIcon;
        auto* obj = EditorUI::createObject(isCustom ? ANCHOR_OBJ_ID : objectID, position);
        if (obj && isCustom && m_editorLayer) {
            auto* sync = getSyncLayer(m_editorLayer);
            sync->attachIcon(obj, PlacedIconConfig{});
            sync->saveAllIcons();
        }
        return obj;
    }
    void moveObject(GameObject* obj, CCPoint offset) {
        EditorUI::moveObject(obj, offset);
        if (obj && obj->m_objectID == ANCHOR_OBJ_ID) this->resyncAndSave();
    }
    void transformObject(GameObject* obj, EditCommand command, bool noSnap) {
        EditorUI::transformObject(obj, command, noSnap);
        if (obj && obj->m_objectID == ANCHOR_OBJ_ID) this->resyncAndSave();
    }
    void ccTouchMoved(CCTouch* touch, CCEvent* event) {
        bool wasCustom = (m_selectedObjectIndex == CUSTOM_BTN_ID);
        s_placingCustomIcon = wasCustom;
        if (wasCustom) m_selectedObjectIndex = ANCHOR_OBJ_ID;
        EditorUI::ccTouchMoved(touch, event);
        s_placingCustomIcon = false;
        if (wasCustom && m_selectedObjectIndex == ANCHOR_OBJ_ID) m_selectedObjectIndex = CUSTOM_BTN_ID;
    }
    void ccTouchEnded(CCTouch* touch, CCEvent* event) { EditorUI::ccTouchEnded(touch, event); this->resyncAndSave(); }
    CCArray* pasteObjects(std::string str, bool keepGroups, bool keepColor) {
        std::optional<PlacedIconConfig> capturedCfg = std::nullopt;
        if (m_editorLayer) {
            auto* sync = getSyncLayer(m_editorLayer);
            auto tryCapture = [&](GameObject* obj) {
                if (!obj || obj->m_objectID != ANCHOR_OBJ_ID) return false;
                if (auto it = sync->m_fields->m_icons.find(obj->m_uniqueID); it != sync->m_fields->m_icons.end()) {
                    capturedCfg = it->second.cfg;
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
        s_pendingPasteCfg = capturedCfg;
        auto* pasted = EditorUI::pasteObjects(str, keepGroups, keepColor);
        s_pendingPasteCfg = std::nullopt;
        if (pasted && m_editorLayer) {
            auto* sync = getSyncLayer(m_editorLayer);
            for (auto* obj : CCArrayExt<GameObject*>(pasted)) {
                if (obj && obj->m_objectID == ANCHOR_OBJ_ID && capturedCfg.has_value() && !sync->m_fields->m_icons.contains(obj->m_uniqueID)) {
                    sync->attachIcon(obj, *capturedCfg);
                }
            }
            sync->saveAllIcons();
        }
        return pasted;
    }
    void undoLastAction(CCObject* sender) { EditorUI::undoLastAction(sender); this->resyncAndSave(); }
    void redoLastAction(CCObject* sender) { EditorUI::redoLastAction(sender); this->resyncAndSave(); }
    void editObject(CCObject* sender) {
        if (m_selectedObject && m_selectedObject->m_objectID == ANCHOR_OBJ_ID && m_editorLayer) {
            auto* sync = getSyncLayer(m_editorLayer);
            if (auto it = sync->m_fields->m_icons.find(m_selectedObject->m_uniqueID); it != sync->m_fields->m_icons.end()) {
                Ref<LevelEditorLayer> editor = m_editorLayer;
                Ref<GameObject> anchor = m_selectedObject;
                if (auto* popup = IconCustomizerPopup::create(it->second.cfg, [editor, anchor](PlacedIconConfig const& updated) {
                    if (!editor || !anchor || !anchor->getParent()) return;
                    auto* layer = getSyncLayer(editor);
                    layer->attachIcon(anchor, updated);
                    layer->saveAllIcons();
                })) {
                    popup->show();
                }
                return;
            }
        }
        EditorUI::editObject(sender);
    }
};
