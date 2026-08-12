#include "../external/MeshRenderingFrameworkAPI.h"
#include "../external/DescriptionFrameworkAPI.cpp"
#include "ClibUtil/editorID.hpp"
#include "SimpleIni.h"
#include "logger.h"

BGSKeyword* featured;
BGSListForm* excludeList;
TESImageSpaceModifier* ism;
std::string soundFX;
FormID playerID = 0x14;

int width;
int height;
int scale;
std::string dir;

// temp variables for menu
std::string imagePath;
std::string titleText;
std::string descText;

std::vector<std::string_view> toggledMenus;

class FeaturedItemMenu : public RE::IMenu {
public:
    static constexpr auto MENU_NAME = "FeaturedItem";

    FeaturedItemMenu() {
        menuFlags.set(RE::UI_MENU_FLAGS::kPausesGame);
        menuFlags.set(RE::UI_MENU_FLAGS::kModal);
        menuFlags.set(RE::UI_MENU_FLAGS::kDisablePauseMenu);

        depthPriority = 10;

        auto loaded = RE::BSScaleformManager::GetSingleton()->LoadMovie(this, uiMovie, "FeaturedItem_movie");
        if (!loaded) {
            logger::warn("Error rendering FeaturedItem menu.");
            return;
        }
    }

    void LoadMenuData() {
        GFxValue root;
        if (!uiMovie->GetVariable(&root, "_root")) {
            logger::warn("Problem getting movie root.");
            return;
        }
        GFxValue data;
        uiMovie->CreateObject(&data);
        data.SetMember("scale", scale);
        data.SetMember("imagePath", imagePath.c_str());
        data.SetMember("title", titleText.c_str());
        data.SetMember("description", descText.c_str());
        root.SetMember("config", data);
    }
};

void Show(StaticFunctionTag*, TESBoundObject* a_form, BSFixedString a_title = "", BSFixedString a_imagePath = "",
          BSFixedString a_text = "") {
    if (!a_form) return;

    titleText = a_title;
    if (titleText.empty()) {
        titleText = a_form->GetName();
    }
    imagePath = a_imagePath;
    if (imagePath.empty()) {
        imagePath = std::format(".\\Data\\{}\\{}.dds", dir, a_form->GetFormID());
        MeshRenderingFrameworkAPI::Mesh::Render(imagePath.c_str(), a_form, width,
                                                height);
    }
    descText = a_text;
    if (descText.empty()) {
        // 1, use translation file
        std::string translationPrefix = "$FeaturedItem_";
        SKSE::Translation::Translate(translationPrefix + clib_util::editorID::get_editorID(a_form), descText);

        // 2, Description Framework
        if (descText.empty() && g_DescriptionFrameworkInterface) {
            descText = g_DescriptionFrameworkInterface->GetDescription(a_form);
        }

        // 3, item's own description
        if (descText.empty()) {
            if (const auto description = a_form->As<RE::TESDescription>()) {
                RE::BSString str;
                description->GetDescription(str, nullptr);
                descText = str;
            }
        }
    }

    excludeList->AddForm(a_form);
    if (ism) {
        RE::ImageSpaceModifierInstanceForm::Trigger(ism, 1, nullptr);
    }
    if (!soundFX.empty()) {
        PlaySound(soundFX.c_str());
    }

    auto uiMessage = UIMessageQueue::GetSingleton();
    uiMessage->AddMessage(FeaturedItemMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kShow, nullptr);

    auto ui = UI::GetSingleton();
    if (!ui) return;

    for (std::string_view menuName : {InventoryMenu::MENU_NAME, ContainerMenu::MENU_NAME, BarterMenu::MENU_NAME,
                                      GiftMenu::MENU_NAME, CraftingMenu::MENU_NAME, HUDMenu::MENU_NAME}) {
        if (ui->IsMenuOpen(menuName)) {
            if (auto menu = UI::GetSingleton()->GetMenu(menuName)) {
                toggledMenus.push_back(menuName);
                menu->uiMovie->SetVisible(false);
                
                // deselect
                GFxValue itemList;
                if (menu->uiMovie->GetVariable(&itemList, "_root.Menu_mc.inventoryLists.itemList")) {
                    GFxValue value;
                    value.SetNumber(-1);
                    itemList.SetMember("selectedIndex", value);
                }
            }
        }
    }
}

void Close() {
    auto uiMessage = UIMessageQueue::GetSingleton();
    uiMessage->AddMessage(FeaturedItemMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kForceHide, nullptr);

    if (ism) {
        ImageSpaceModifierInstanceForm::Stop(ism);
    }
    imagePath.clear();
    titleText.clear();
    descText.clear();

    auto ui = UI::GetSingleton();
    if (!ui || toggledMenus.empty()) return;
    for (auto menuName : toggledMenus) {
        if (auto menu = UI::GetSingleton()->GetMenu(menuName)) {
            menu->uiMovie->SetVisible(true);
        }
    }
    toggledMenus.clear();
}

class EventSink : public BSTEventSink<TESContainerChangedEvent>, public BSTEventSink<SKSE::ModCallbackEvent> {
    BSEventNotifyControl ProcessEvent(const TESContainerChangedEvent* event,
                                      BSTEventSource<TESContainerChangedEvent>*) {
        if (!event || event->newContainer != playerID) return BSEventNotifyControl::kContinue;
        TESBoundObject* form = TESForm::LookupByID<TESBoundObject>(event->baseObj);
        if (!form || excludeList->HasForm(form)) return BSEventNotifyControl::kContinue;
        auto keywordForm = form->As<BGSKeywordForm>();
        if (!keywordForm) return BSEventNotifyControl::kContinue;

        if (keywordForm->HasKeyword(featured)) {
            Show(nullptr, form);
        }

        return BSEventNotifyControl::kContinue;
    }

    BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* event, BSTEventSource<SKSE::ModCallbackEvent>*) {
        if (event) {
            if (event->eventName == "FeaturedItem_Close") {
                Close();
            } else if (event->eventName == "FeaturedItem_Load") {
                auto menu = UI::GetSingleton()->GetMenu<FeaturedItemMenu>();
                if (menu) menu->LoadMenuData();
            }
        }
        return BSEventNotifyControl::kContinue;
    };
};

bool PapyrusBinder(RE::BSScript::IVirtualMachine* vm) {
    vm->RegisterFunction("Show", "FeaturedItems", Show);

    return false;
}

bool Setup() {
    featured = TESForm::LookupByEditorID<BGSKeyword>("FeaturedItem");
    excludeList = TESForm::LookupByEditorID<BGSListForm>("FeaturedItem_ExcludeList");
    return featured && excludeList;
}

bool LoadConfig() {
    CSimpleIniA ini;
    if (ini.LoadFile("Data/SKSE/Plugins/Featured Items.ini") == SI_OK) {
        width = std::stoi(ini.GetValue("Image", "iWidth", "800"));
        height = std::stoi(ini.GetValue("Image", "iHeight", "400"));
        scale = std::stoi(ini.GetValue("Image", "iScale", "100"));
        dir = ini.GetValue("Path", "sDir", "FeaturedItem");
        soundFX = ini.GetValue("Forms", "sSoundFX", "");
        std::string imageSpace = ini.GetValue("Forms", "sImageSpace", "");
        if (!imageSpace.empty()) {
            ism = TESForm::LookupByEditorID<TESImageSpaceModifier>(imageSpace);
        }
        return true;
    } else {
        return false;
    }
}

void OnMessage(SKSE::MessagingInterface::Message* message) {
    if (message->type == SKSE::MessagingInterface::kDataLoaded) {
        if (Setup() && LoadConfig()) {
            static EventSink g_sink;
            ScriptEventSourceHolder::GetSingleton()->AddEventSink<TESContainerChangedEvent>(&g_sink);
            SKSE::GetModCallbackEventSource()->AddEventSink<SKSE::ModCallbackEvent>(&g_sink);
            RE::UI::GetSingleton()->Register(FeaturedItemMenu::MENU_NAME,
                                             []() -> RE::IMenu* { return new FeaturedItemMenu(); });
        }
    } else if (message->type == SKSE::MessagingInterface::kPostPostLoad) {
        DescriptionFrameworkAPI::GetDescriptionFrameworkInterface001();
        logger::info("Description Framework installed: {}", g_DescriptionFrameworkInterface != nullptr);
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SetupLog();
    SKSE::Init(skse);
    SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
    SKSE::GetPapyrusInterface()->Register(PapyrusBinder);
    return true;
}
