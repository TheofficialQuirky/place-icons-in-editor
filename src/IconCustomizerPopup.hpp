#pragma once
#include "PlacedIconConfig.hpp"
#include <Geode/ui/Popup.hpp>
#include <functional>
class IconCustomizerPopup : public geode::Popup {
protected:
    PlacedIconConfig m_cfg;
    std::function<void(PlacedIconConfig const&)> m_onChanged;
    SimplePlayer* m_preview = nullptr;
    cocos2d::CCMenu* m_modeMenu = nullptr;
    cocos2d::CCMenu* m_cardsMenu = nullptr;
    CCMenuItemToggler* m_glowToggle = nullptr;
    bool init(PlacedIconConfig cfg, std::function<void(PlacedIconConfig const&)> onChanged);
    void rebuildSelectors();
    void syncUI();
    void openColorPicker(const char* title, int current, int PlacedIconConfig::* field);
    void onSelectMode(CCObject* sender);
    void onOpenIconMenu(CCObject*);
    void onOpenCol1(CCObject*);
    void onOpenCol2(CCObject*);
    void onOpenGlowCol(CCObject*);
    void onToggleGlow(CCObject*);
    void onToggleMini(CCObject*);
    void onUseMyIcon(CCObject*);
public:
    static IconCustomizerPopup* create(
        PlacedIconConfig cfg,
        std::function<void(PlacedIconConfig const&)> onChanged
    );
};
