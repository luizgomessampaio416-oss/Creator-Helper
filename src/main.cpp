#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/modify/SetGroupIDLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

static std::set<std::string> g_previewedPortalKeys;
static std::string g_currentLevelKey;
static int g_capturedCustomFilterID = 0;
static bool g_forceSelectFilterActive = false;

// Estado real sincronizado direto com os toggles TRACE OUT e TRACE IN do SetGroupIDLayer
static bool g_traceOutActive = false;
static bool g_traceInActive = false;

static std::string makePortalKey(GameObject* obj) {
    if (!obj) return "";
    int ix = static_cast<int>(std::round(obj->getPositionX() * 10.0f));
    int iy = static_cast<int>(std::round(obj->getPositionY() * 10.0f));
    return std::to_string(obj->m_objectID) + "_" + std::to_string(ix) + "_" + std::to_string(iy);
}

static std::string makeLevelSaveKey(GJGameLevel* level) {
    if (!level) return "preview_default";
    std::string name = level->m_levelName.empty() ? "unnamed" : level->m_levelName;
    return "preview_" + std::to_string(level->m_levelID.value()) + "_" + name;
}

static void loadLevelPreviews(GJGameLevel* level) {
    g_previewedPortalKeys.clear();
    g_currentLevelKey = makeLevelSaveKey(level);
    auto saved = Mod::get()->getSavedValue<std::vector<std::string>>(g_currentLevelKey);
    for (auto const& k : saved) {
        g_previewedPortalKeys.insert(k);
    }
}

static void saveLevelPreviews() {
    if (g_currentLevelKey.empty()) return;
    std::vector<std::string> list(g_previewedPortalKeys.begin(), g_previewedPortalKeys.end());
    Mod::get()->setSavedValue(g_currentLevelKey, list);
}

static bool isBoundedGamemodePortal(int id, float& outHeight) {
    switch (id) {
        case 13:   // Ship Portal (10 blocos = 300)
        case 111:  // UFO Portal (10 blocos = 300)
        case 1331: // Wave Portal (10 blocos = 300)
        case 1933: // Swing Portal (10 blocos = 300)
            outHeight = 300.0f;
            return true;
        case 47:   // Ball Portal (8 blocos = 240)
        case 660:  // Spider Portal (8 blocos = 240)
            outHeight = 240.0f;
            return true;
        default:
            return false;
    }
}

static bool isActualTriggerID(int id) {
    if (id == 31) return false;
    return true;
}

static std::string getTriggerFriendlyName(int id) {
    switch (id) {
        case 22:   return "Transitions (22)";
        case 23:   return "Transitions (23)";
        case 24:   return "Transitions (24)";
        case 25:   return "Transitions (25)";
        case 26:   return "Transitions (26)";
        case 27:   return "Transitions (27)";
        case 28:   return "Transitions (28)";
        case 29:   return "Color (BG)";
        case 30:   return "Color (Ground)";
        case 32:   return "Enable Ghost Trail";
        case 33:   return "Disable Ghost Trail";
        case 55:   return "Transitions (55)";
        case 56:   return "Transitions (56)";
        case 57:   return "Transitions (57)";
        case 58:   return "Transitions (58)";
        case 59:   return "Transitions (59)";
        case 105:  return "Color (Obj)";
        case 201:  return "Scale / Zoom Legacy";
        case 202:  return "Scale / Zoom Legacy";
        case 203:  return "Scale / Zoom Legacy";
        case 744:  return "Color (3DL)";
        case 899:  return "Color";
        case 900:  return "Color (Ground 2)";
        case 901:  return "Move";
        case 915:  return "Color (Line)";
        case 1006: return "Pulse";
        case 1007: return "Alpha";
        case 1049: return "Toggle";
        case 1268: return "Spawn";
        case 1346: return "Rotate";
        case 1347: return "Follow";
        case 1520: return "Shake";
        case 1585: return "Animate";
        case 1595: return "Touch";
        case 1611: return "Count";
        case 1612: return "Hide Player";
        case 1613: return "Show Player";
        case 1616: return "Stop";
        case 1811: return "Instant Count";
        case 1814: return "Follow Player Y";
        case 1815: return "Collision";
        case 1817: return "Pickup";
        case 1912: return "Random";
        case 1913: return "Zoom Camera";
        case 1914: return "Static Camera";
        case 1916: return "Offset Camera";
        case 1932: return "Enter Effect";
        case 1934: return "Song";
        case 1935: return "TimeWarp";
        case 2015: return "Rotate Gameplay";
        case 2062: return "Edge Camera";
        case 2067: return "Scale";
        case 2068: return "Adv. Random";
        case 2899: return "Options";
        case 2900: return "Enable Trail";
        case 2901: return "Disable Trail";
        case 2903: return "BG Speed";
        case 2904: return "MG Speed";
        case 2905: return "Shock Wave";
        case 2907: return "Shock Line";
        case 2909: return "Glitch";
        case 2910: return "Chromatic";
        case 2911: return "Chromatic Glitch";
        case 2912: return "Pixelate";
        case 2913: return "Lens Circle";
        case 2914: return "Radial Blur";
        case 2915: return "Motion Blur";
        case 2916: return "Bulge";
        case 2917: return "Pinch";
        case 2919: return "Gray Scale";
        case 2920: return "Sepia";
        case 2921: return "Invert Color";
        case 2922: return "Hue";
        case 2923: return "Edit Song";
        case 2924: return "Edit SFX";
        case 2999: return "Setup MG";
        case 3006: return "Area Move";
        case 3007: return "Area Rotate";
        case 3008: return "Area Scale";
        case 3009: return "Area Fade";
        case 3010: return "Area Tint";
        case 3011: return "Edit Area Move";
        case 3012: return "Edit Area Rotate";
        case 3013: return "Edit Area Scale";
        case 3014: return "Edit Area Fade";
        case 3015: return "Edit Area Tint";
        case 3016: return "Adv. Follow";
        case 3017: return "Edit Adv. Follow";
        case 3018: return "Re-Target Adv. Follow";
        case 3022: return "Teleport";
        case 3024: return "Keyframe";
        case 3029: return "Change BG";
        case 3030: return "Change GR";
        case 3031: return "Change MG";
        case 3033: return "Keyframe Anim";
        case 3600: return "End";
        case 3602: return "SFX";
        case 3603: return "Event Link";
        case 3604: return "UI Settings";
        case 3605: return "Visibility Link";
        case 3606: return "BG Color";
        case 3607: return "Sequence";
        case 3608: return "Spawn Particle";
        case 3609: return "Instant Collision";
        case 3612: return "MG Color";
        case 3613: return "Persistent Item";
        case 3614: return "Timer";
        case 3615: return "Timer Event";
        case 3617: return "Timer Control";
        case 3618: return "Reset";
        case 3619: return "Item Edit";
        case 3620: return "Item Compare";
        case 3641: return "State Block";
        case 3642: return "Force Block";
        case 3660: return "Player Control";
        case 3661: return "Link Visible";
        case 3662: return "Gradient";
        default:   return "Trigger ID " + std::to_string(id);
    }
}

static bool objectHasGroup(GameObject* obj, int groupID) {
    if (!obj || groupID <= 0 || !obj->m_groups) return false;
    for (int i = 0; i < 10; ++i) {
        if (obj->m_groups->at(i) == groupID) return true;
    }
    return false;
}

static int getStaticCameraTargetGroup(GameObject* obj) {
    if (!obj || obj->m_objectID != 1914) return 0;
    if (auto eff = typeinfo_cast<EffectGameObject*>(obj)) {
        if (eff->m_targetGroupID > 0) return eff->m_targetGroupID;
        if (eff->m_centerGroupID > 0) return eff->m_centerGroupID;
    }
    return 0;
}

class TriggerInfoPopup : public geode::Popup {
protected:
    bool init() {
        if (!Popup::init(330.0f, 240.0f)) return false;

        this->setTitle("Trigger & Group Info");

        auto lel = LevelEditorLayer::get();
        auto ui = EditorUI::get();
        if (!lel || !lel->m_objects) return true;

        int totalTriggers = 0;
        std::map<std::string, int> triggerCounts;

        for (auto* obj : CCArrayExt<GameObject*>(lel->m_objects)) {
            if (!obj) continue;
            if (obj->m_objectType == GameObjectType::Modifier && isActualTriggerID(obj->m_objectID)) {
                totalTriggers++;
                triggerCounts[getTriggerFriendlyName(obj->m_objectID)]++;
            }
        }

        std::map<int, int> groupObjectCounts;
        if (ui) {
            if (auto selected = ui->getSelectedObjects()) {
                for (auto* obj : CCArrayExt<GameObject*>(selected)) {
                    if (!obj) continue;
                    if (obj->m_groups) {
                        for (int i = 0; i < 10; ++i) {
                            int gid = obj->m_groups->at(i);
                            if (gid > 0) groupObjectCounts[gid] = 0;
                        }
                    }
                    if (auto eff = typeinfo_cast<EffectGameObject*>(obj)) {
                        if (eff->m_targetGroupID > 0) {
                            groupObjectCounts[eff->m_targetGroupID] = 0;
                        }
                        if (eff->m_centerGroupID > 0) {
                            groupObjectCounts[eff->m_centerGroupID] = 0;
                        }
                    }
                }
            }
        }

        if (!groupObjectCounts.empty()) {
            for (auto* obj : CCArrayExt<GameObject*>(lel->m_objects)) {
                if (!obj) continue;
                for (auto& [gid, count] : groupObjectCounts) {
                    if (objectHasGroup(obj, gid)) {
                        count++;
                    }
                }
            }
        }

        std::vector<std::string> lines;
        lines.push_back("Total de Triggers no Level: " + std::to_string(totalTriggers));
        lines.push_back("------------------------------");

        if (!groupObjectCounts.empty()) {
            lines.push_back("[Objetos nos Groups Selecionados]");
            for (auto const& [gid, count] : groupObjectCounts) {
                lines.push_back("Group " + std::to_string(gid) + ": " + std::to_string(count) + " objeto(s)");
            }
            lines.push_back("------------------------------");
        }

        if (triggerCounts.empty()) {
            lines.push_back("Nenhum trigger encontrado.");
        } else {
            lines.push_back("[Detalhamento por Tipo]");
            std::vector<std::pair<std::string, int>> sorted(triggerCounts.begin(), triggerCounts.end());
            std::sort(sorted.begin(), sorted.end(), [](auto const& a, auto const& b) {
                return a.second > b.second;
            });
            for (auto const& [name, count] : sorted) {
                lines.push_back(name + ": " + std::to_string(count));
            }
        }

        auto layerSize = m_mainLayer->getContentSize();
        float scrollW = 290.0f;
        float scrollH = 175.0f;

        auto bg = CCScale9Sprite::create("square02b_001.png");
        bg->setColor({0, 0, 0});
        bg->setOpacity(90);
        bg->setContentSize({scrollW, scrollH});
        bg->setPosition({layerSize.width * 0.5f, layerSize.height * 0.5f - 12.0f});
        m_mainLayer->addChild(bg);

        auto scroll = ScrollLayer::create({scrollW, scrollH});
        scroll->setAnchorPoint({0.5f, 0.5f});
        scroll->ignoreAnchorPointForPosition(false);
        scroll->setPosition({layerSize.width * 0.5f, layerSize.height * 0.5f - 12.0f});

        float lineHeight = 18.0f;
        float contentH = std::max(scrollH, static_cast<float>(lines.size()) * lineHeight + 14.0f);
        scroll->m_contentLayer->setContentSize({scrollW, contentH});

        for (size_t i = 0; i < lines.size(); ++i) {
            auto lbl = CCLabelBMFont::create(lines[i].c_str(), "bigFont.fnt");
            lbl->setScale(0.40f);
            lbl->setAnchorPoint({0.5f, 0.5f});
            float y = contentH - 14.0f - static_cast<float>(i) * lineHeight;
            lbl->setPosition({scrollW * 0.5f, y});

            if (i == 0) {
                lbl->setColor({255, 230, 80});
            } else if (!lines[i].empty() && lines[i][0] == '[') {
                lbl->setColor({100, 220, 255});
            }
            scroll->m_contentLayer->addChild(lbl);
        }

        scroll->moveToTop();
        m_mainLayer->addChild(scroll);

        return true;
    }

public:
    static TriggerInfoPopup* create() {
        auto ret = new TriggerInfoPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// Sincroniza diretamente com os toggles TRACE OUT e TRACE IN da barra lateral do SetGroupIDLayer
class $modify(CreatorHelperSetGroupIDLayer, SetGroupIDLayer) {
    void syncTraceToggles() {
        if (!m_buttonMenu) return;
        for (auto* node : CCArrayExt<CCNode*>(m_buttonMenu->getChildren())) {
            auto toggler = typeinfo_cast<CCMenuItemToggler*>(node);
            if (!toggler) continue;
            std::string id = toggler->getID();
            if (id.find("trace-out") != std::string::npos) {
                g_traceOutActive = toggler->isToggled();
            } else if (id.find("trace-in") != std::string::npos) {
                g_traceInActive = toggler->isToggled();
            }
        }
    }

    $override
    bool init(GameObject* obj, CCArray* objs) {
        if (!SetGroupIDLayer::init(obj, objs)) return false;
        this->syncTraceToggles();
        return true;
    }

    $override
    void onClose(CCObject* sender) {
        this->syncTraceToggles();
        SetGroupIDLayer::onClose(sender);
    }
};

class $modify(CreatorHelperEditorPauseLayer, EditorPauseLayer) {
    $override
    void onSaveAndExit(CCObject* sender) {
        saveLevelPreviews();
        EditorPauseLayer::onSaveAndExit(sender);
    }

    $override
    void onSaveAndPlay(CCObject* sender) {
        saveLevelPreviews();
        EditorPauseLayer::onSaveAndPlay(sender);
    }
};

class $modify(CreatorHelperEditorUI, EditorUI) {
    struct Fields {
        CCMenu* m_topMenu = nullptr;
        CCMenu* m_sideMenu = nullptr;
        CCMenuItemSpriteExtra* m_previewBtn = nullptr;
        CCMenuItemSpriteExtra* m_filterBtn = nullptr;
        CCMenuItemSpriteExtra* m_triggerInfoBtn = nullptr;
        bool m_isFilteringSelection = false;
    };

    bool isAnySelectedPortalPreviewed() {
        auto selected = this->getSelectedObjects();
        if (!selected) return false;
        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            if (obj && g_previewedPortalKeys.count(makePortalKey(obj)) > 0) {
                return true;
            }
        }
        return false;
    }

    void updatePreviewButtonVisual() {
        if (!m_fields->m_previewBtn) return;
        bool active = this->isAnySelectedPortalPreviewed();
        auto newSpr = CCSprite::createWithSpriteFrameName(active ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png");
        newSpr->setScale(0.68f);
        m_fields->m_previewBtn->setNormalImage(newSpr);
    }

    void updateFilterButtonVisual() {
        if (!m_fields->m_filterBtn) return;
        if (auto spr = typeinfo_cast<ButtonSprite*>(m_fields->m_filterBtn->getNormalImage())) {
            spr->updateBGImage(g_forceSelectFilterActive ? "GJ_button_01.png" : "GJ_button_04.png");
        }
    }

    void onToggleSelectFilter(CCObject*) {
        g_forceSelectFilterActive = !g_forceSelectFilterActive;
        if (g_forceSelectFilterActive) {
            if (auto sel = this->getSelectedObjects()) {
                if (sel->count() > 0) {
                    if (auto first = typeinfo_cast<GameObject*>(sel->objectAtIndex(0))) {
                        g_capturedCustomFilterID = first->m_objectID;
                    }
                }
            }
        }
        updateFilterButtonVisual();
        Notification::create(
            g_forceSelectFilterActive ? "Select Filter: ON" : "Select Filter: OFF",
            NotificationIcon::Info,
            0.8f
        )->show();
    }

    void onToggleObjectPreview(CCObject*) {
        auto selected = this->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            Notification::create("Selecione um portal primeiro!", NotificationIcon::Warning, 1.0f)->show();
            return;
        }

        int toggledCount = 0;
        bool turnOn = !this->isAnySelectedPortalPreviewed();

        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            if (!obj) continue;
            float dummyH = 0.0f;
            if (isBoundedGamemodePortal(obj->m_objectID, dummyH)) {
                std::string key = makePortalKey(obj);
                if (turnOn) {
                    g_previewedPortalKeys.insert(key);
                } else {
                    g_previewedPortalKeys.erase(key);
                }
                toggledCount++;
            }
        }

        if (toggledCount == 0) {
            Notification::create("Nenhum portal de modo selecionado!", NotificationIcon::Warning, 1.0f)->show();
            return;
        }

        updatePreviewButtonVisual();
        Notification::create(
            turnOn ? "Portal Preview: ON" : "Portal Preview: OFF",
            NotificationIcon::Info,
            0.8f
        )->show();
    }

    void onShowTriggerInfo(CCObject*) {
        if (auto popup = TriggerInfoPopup::create()) {
            popup->show();
        }
    }

    CCArray* filterObjectsArray(CCArray* objs) {
        if (!objs || objs->count() == 0) return objs;
        if (!Mod::get()->getSettingValue<bool>("enabled") ||
            !Mod::get()->getSettingValue<bool>("fix-select-filter")) {
            return objs;
        }

        auto gm = GameManager::sharedState();
        int filterMode = gm->getIntGameVariable("0004");
        bool customFilterActive = g_forceSelectFilterActive || gm->getGameVariable("0068") || (filterMode == 2);
        bool staticFilterActive = gm->getGameVariable("0064") || (filterMode == 1);

        int filterObjectID = gm->getIntGameVariable("0005");
        if ((g_forceSelectFilterActive || filterObjectID <= 0) && g_capturedCustomFilterID > 0) {
            filterObjectID = g_capturedCustomFilterID;
        }

        bool filterObjEnabled = (customFilterActive || staticFilterActive) && (filterObjectID > 0);

        bool filterGrpEnabled = gm->getGameVariable("0065");
        int filterGroupID = gm->getIntGameVariable("0006");

        bool filterColEnabled = gm->getGameVariable("0066");
        int filterColorID = gm->getIntGameVariable("0007");

        if (!filterObjEnabled && (!filterGrpEnabled || filterGroupID <= 0) && (!filterColEnabled || filterColorID <= 0)) {
            return objs;
        }

        auto filtered = CCArray::create();
        for (auto* obj : CCArrayExt<GameObject*>(objs)) {
            if (!obj) continue;

            if (filterObjEnabled && obj->m_objectID != filterObjectID) {
                continue;
            }
            if (filterGrpEnabled && filterGroupID > 0 && !objectHasGroup(obj, filterGroupID)) {
                continue;
            }
            if (filterColEnabled && filterColorID > 0) {
                int baseCol = obj->m_baseColor ? obj->m_baseColor->m_colorID : 0;
                int detailCol = obj->m_detailColor ? obj->m_detailColor->m_colorID : 0;
                if (baseCol != filterColorID && detailCol != filterColorID) {
                    continue;
                }
            }
            filtered->addObject(obj);
        }
        return filtered;
    }

    $override
    bool init(LevelEditorLayer* editorLayer) {
        g_capturedCustomFilterID = 0;
        g_forceSelectFilterActive = false;
        loadLevelPreviews(editorLayer ? editorLayer->m_level : nullptr);
        if (!EditorUI::init(editorLayer)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto topMenu = CCMenu::create();
        topMenu->setPosition({0, 0});
        topMenu->setID("creator-helper-top-menu"_spr);
        this->addChild(topMenu, 100);
        m_fields->m_topMenu = topMenu;

        auto infoSpr = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
        infoSpr->setScale(0.85f);
        auto infoBtn = CCMenuItemSpriteExtra::create(
            infoSpr, this, menu_selector(CreatorHelperEditorUI::onShowTriggerInfo)
        );
        infoBtn->setPosition({winSize.width - 178.0f, winSize.height - 20.0f});
        infoBtn->setID("trigger-info-btn"_spr);
        topMenu->addChild(infoBtn);
        m_fields->m_triggerInfoBtn = infoBtn;

        auto sideMenu = CCMenu::create();
        sideMenu->setPosition({0, 0});
        sideMenu->setID("creator-helper-side-menu"_spr);
        this->addChild(sideMenu, 100);
        m_fields->m_sideMenu = sideMenu;

        // Visual nativo identico ao SetGroupIDLayer: texto dourado "PREVIEW" + caixinha GJ_checkOff/On
        auto previewLabel = CCLabelBMFont::create("PREVIEW", "goldFont.fnt");
        previewLabel->setScale(0.32f);
        previewLabel->setPosition({winSize.width - 134.0f, winSize.height - 102.0f});
        previewLabel->setID("portal-preview-label"_spr);
        sideMenu->addChild(previewLabel);

        auto checkSpr = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        checkSpr->setScale(0.68f);
        auto previewBtn = CCMenuItemSpriteExtra::create(
            checkSpr, this, menu_selector(CreatorHelperEditorUI::onToggleObjectPreview)
        );
        previewBtn->setPosition({winSize.width - 134.0f, winSize.height - 118.0f});
        previewBtn->setID("portal-preview-btn"_spr);
        sideMenu->addChild(previewBtn);
        m_fields->m_previewBtn = previewBtn;
        updatePreviewButtonVisual();

        auto filterSpr = ButtonSprite::create("FLT", 22, true, "bigFont.fnt", "GJ_button_04.png", 20.0f, 0.30f);
        auto filterBtn = CCMenuItemSpriteExtra::create(
            filterSpr, this, menu_selector(CreatorHelperEditorUI::onToggleSelectFilter)
        );
        filterBtn->setPosition({winSize.width - 134.0f, winSize.height - 144.0f});
        filterBtn->setID("select-filter-btn"_spr);
        sideMenu->addChild(filterBtn);
        m_fields->m_filterBtn = filterBtn;
        updateFilterButtonVisual();

        return true;
    }

    $override
    void selectObject(GameObject* obj, bool ignoreFilters) {
        if (obj) {
            g_capturedCustomFilterID = obj->m_objectID;
        }
        EditorUI::selectObject(obj, ignoreFilters);
        this->updatePreviewButtonVisual();
    }

    $override
    void deselectAll() {
        EditorUI::deselectAll();
        this->updatePreviewButtonVisual();
    }

    $override
    void selectObjects(CCArray* objs, bool ignoreFilters) {
        if (m_fields->m_isFilteringSelection || !objs || objs->count() <= 1) {
            EditorUI::selectObjects(objs, ignoreFilters);
            this->updatePreviewButtonVisual();
            return;
        }

        m_fields->m_isFilteringSelection = true;
        auto filtered = this->filterObjectsArray(objs);
        EditorUI::selectObjects(filtered, ignoreFilters);
        m_fields->m_isFilteringSelection = false;
        this->updatePreviewButtonVisual();
    }

    $override
    void selectAll() {
        EditorUI::selectAll();
        if (auto sel = this->getSelectedObjects()) {
            if (sel->count() > 1) {
                auto filtered = this->filterObjectsArray(sel);
                if (filtered->count() != sel->count()) {
                    m_fields->m_isFilteringSelection = true;
                    this->deselectAll();
                    if (filtered->count() > 0) {
                        this->selectObjects(filtered, true);
                    }
                    m_fields->m_isFilteringSelection = false;
                }
            }
        }
        this->updatePreviewButtonVisual();
    }

    $override
    void selectAllWithDirection(bool left) {
        EditorUI::selectAllWithDirection(left);
        if (auto sel = this->getSelectedObjects()) {
            if (sel->count() > 1) {
                auto filtered = this->filterObjectsArray(sel);
                if (filtered->count() != sel->count()) {
                    m_fields->m_isFilteringSelection = true;
                    this->deselectAll();
                    if (filtered->count() > 0) {
                        this->selectObjects(filtered, true);
                    }
                    m_fields->m_isFilteringSelection = false;
                }
            }
        }
        this->updatePreviewButtonVisual();
    }
};

class $modify(CreatorHelperEditorLayer, LevelEditorLayer) {
    struct Fields {
        CCDrawNode* m_helperDraw = nullptr;
    };

    $override
    void removeObject(GameObject* obj, bool noUndo) {
        if (obj) {
            g_previewedPortalKeys.erase(makePortalKey(obj));
        }
        LevelEditorLayer::removeObject(obj, noUndo);
    }

    $override
    void updateVisibility(float dt) {
        LevelEditorLayer::updateVisibility(dt);

        bool isTesting = (m_playbackMode != PlaybackMode::Not);

        if (m_editorUI) {
            if (auto topMenu = m_editorUI->getChildByID("creator-helper-top-menu"_spr)) {
                topMenu->setVisible(!isTesting);
            }
            if (auto sideMenu = m_editorUI->getChildByID("creator-helper-side-menu"_spr)) {
                sideMenu->setVisible(!isTesting);
            }
        }

        if (!m_fields->m_helperDraw) {
            m_fields->m_helperDraw = CCDrawNode::create();
            if (m_objectLayer) {
                m_objectLayer->addChild(m_fields->m_helperDraw, 9999);
            } else {
                this->addChild(m_fields->m_helperDraw, 9999);
            }
        }

        auto drawNode = m_fields->m_helperDraw;
        drawNode->clear();

        if (!Mod::get()->getSettingValue<bool>("enabled")) return;

        bool doPortalPreview = Mod::get()->getSettingValue<bool>("portal-preview");
        bool doStaticTrace = Mod::get()->getSettingValue<bool>("static-camera-trace");

        // 1. Preview infinito para esquerda e direita
        if (doPortalPreview && !g_previewedPortalKeys.empty() && m_objects) {
            for (auto* obj : CCArrayExt<GameObject*>(m_objects)) {
                if (!obj) continue;
                float boundHeight = 0.0f;
                if (!isBoundedGamemodePortal(obj->m_objectID, boundHeight)) continue;
                if (g_previewedPortalKeys.count(makePortalKey(obj)) == 0) continue;

                CCPoint pos = obj->getPosition();
                float halfH = boundHeight * 0.5f;
                float botY = std::floor((pos.y - halfH + 15.0f) / 30.0f) * 30.0f;
                float topY = botY + boundHeight;
                float startX = pos.x - 2500.0f;
                float endX = pos.x + 2500.0f;

                ccColor4F borderCol = ccc4f(0.4f, 0.85f, 1.0f, 0.85f);
                drawNode->drawSegment(ccp(startX, topY), ccp(endX, topY), 1.0f, borderCol);
                drawNode->drawSegment(ccp(startX, botY), ccp(endX, botY), 1.0f, borderCol);
            }
        }

        // 2. Trace Out e Trace In sincronizados com os toggles reais do SetGroupIDLayer
        if (!m_editorUI || !doStaticTrace || !m_objects) return;

        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) return;

        if (!g_traceOutActive && !g_traceInActive) return;

        ccColor4F traceCol = ccc4f(0.0f, 1.0f, 0.45f, 0.9f);

        for (auto* obj : CCArrayExt<GameObject*>(selected)) {
            if (!obj) continue;

            // TRACE OUT: Static Camera selecionada -> aponta para TODOS os objetos com o Group ID dela
            if (g_traceOutActive && obj->m_objectID == 1914) {
                int camTargetGID = getStaticCameraTargetGroup(obj);
                if (camTargetGID > 0) {
                    CCPoint startPos = obj->getPosition();
                    for (auto* target : CCArrayExt<GameObject*>(m_objects)) {
                        if (!target || target == obj) continue;
                        if (objectHasGroup(target, camTargetGID)) {
                            CCPoint endPos = target->getPosition();
                            drawNode->drawSegment(startPos, endPos, 1.2f, traceCol);
                            drawNode->drawDot(endPos, 3.5f, traceCol);
                        }
                    }
                }
            }

            // TRACE IN: Objeto selecionado -> aponta para qualquer Static Camera que mire no Group ID dele
            if (g_traceInActive && obj->m_groups) {
                std::vector<int> objGroups;
                for (int i = 0; i < 10; ++i) {
                    int gid = obj->m_groups->at(i);
                    if (gid > 0) objGroups.push_back(gid);
                }

                if (!objGroups.empty()) {
                    CCPoint objPos = obj->getPosition();
                    for (auto* other : CCArrayExt<GameObject*>(m_objects)) {
                        if (!other || other == obj || other->m_objectID != 1914) continue;
                        int camTargetGID = getStaticCameraTargetGroup(other);
                        if (camTargetGID > 0 && std::find(objGroups.begin(), objGroups.end(), camTargetGID) != objGroups.end()) {
                            CCPoint camPos = other->getPosition();
                            drawNode->drawSegment(objPos, camPos, 1.2f, traceCol);
                            drawNode->drawDot(camPos, 3.5f, traceCol);
                        }
                    }
                }
            }
        }
    }
};
