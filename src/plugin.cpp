#include "../external/MeshRenderingFrameworkAPI.h"
#include "ClibUtil/editorID.hpp"
#include "SimpleIni.h"
#include "logger.h"

BGSKeyword* featured;
BGSListForm* excludeList;
TESImageSpaceModifier* ism;
FormID playerID = 0x14;

int width;
int height;
int scale;
std::string dir;

// temp variables for menu
std::string imagePath;
std::string titleText;
std::string descText;

class FeaturedItemMenu : public RE::IMenu {
public:
    static constexpr auto MENU_NAME = "FeaturedItem";

    FeaturedItemMenu() {
        menuFlags.set(RE::UI_MENU_FLAGS::kPausesGame);
        menuFlags.set(RE::UI_MENU_FLAGS::kModal);
        menuFlags.set(RE::UI_MENU_FLAGS::kDisablePauseMenu);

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
    auto id = clib_util::editorID::get_editorID(a_form);
    titleText = a_title.empty() ? a_form->GetName() : a_title;
    if (a_imagePath.empty()) {
        a_imagePath = std::format(".\\Data\\{}\\{}.dds", dir, id);
        MeshRenderingFrameworkAPI::Mesh::Render(a_imagePath.c_str(), a_form, width,
                                                height);
    }
    imagePath = a_imagePath;
    descText = a_text;
    if (a_text.empty()) {
        if (const auto description = a_form->As<RE::TESDescription>()) {
            RE::BSString str;
            description->GetDescription(str, nullptr);
            descText = str;
        }
    }

    auto uiMessage = UIMessageQueue::GetSingleton();
    uiMessage->AddMessage(HUDMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
    uiMessage->AddMessage(FeaturedItemMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kShow, nullptr);
}

void Close() {
    auto uiMessage = UIMessageQueue::GetSingleton();
    uiMessage->AddMessage(FeaturedItemMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kForceHide, nullptr);
    uiMessage->AddMessage(HUDMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kShow, nullptr);
    if (ism) {
        ImageSpaceModifierInstanceForm::Stop(ism);
    }
    imagePath.clear();
    titleText.clear();
    descText.clear();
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
            if (ism) {
                RE::ImageSpaceModifierInstanceForm::Trigger(ism, 1, nullptr);
            }
            // excludeList->AddForm(form);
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
    ism = TESForm::LookupByEditorID<TESImageSpaceModifier>("FeaturedItem_IMSM");
    return featured && excludeList;
}

bool LoadConfig() {
    CSimpleIniA ini;
    if (ini.LoadFile("Data/SKSE/Plugins/Featured Items.ini") == SI_OK) {
        width = std::stoi(ini.GetValue("Image", "iWidth", "800"));
        height = std::stoi(ini.GetValue("Image", "iHeight", "400"));
        scale = std::stoi(ini.GetValue("Image", "iScale", "100"));
        dir = ini.GetValue("Path", "sDir", "FeaturedItem");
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
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SetupLog();
    SKSE::Init(skse);
    SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
    SKSE::GetPapyrusInterface()->Register(PapyrusBinder);
    return true;
}
