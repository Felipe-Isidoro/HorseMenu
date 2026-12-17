#include "Menu.hpp"

#include "core/commands/Commands.hpp"
#include "core/frontend/manager/UIManager.hpp"
#include "core/renderer/Renderer.hpp"
#include "game/backend/FiberPool.hpp"
#include "game/backend/ScriptMgr.hpp"
#include "game/frontend/fonts/Fonts.hpp"
#include "game/pointers/Pointers.hpp"
#include "submenus/Debug.hpp"
#include "submenus/Network.hpp"
#include "submenus/Players.hpp"
#include "submenus/Recovery.hpp"
#include "submenus/Self.hpp"
#include "submenus/Settings.hpp"
#include "submenus/Teleport.hpp"
#include "submenus/World.hpp"

namespace YimMenu
{
	void Menu::Init()
	{
		// Arguably the only place this file should be edited at for more menus
		UIManager::AddSubmenu(std::make_shared<Submenus::Self>());
		UIManager::AddSubmenu(std::make_shared<Submenus::Teleport>());
		UIManager::AddSubmenu(std::make_shared<Submenus::Network>());
		UIManager::AddSubmenu(std::make_shared<Submenus::Players>());
		UIManager::AddSubmenu(std::make_shared<Submenus::World>());
		UIManager::AddSubmenu(std::make_shared<Submenus::Recovery>());
		UIManager::AddSubmenu(std::make_shared<Submenus::Settings>());
		UIManager::AddSubmenu(std::make_shared<Submenus::Debug>());

		Renderer::AddRendererCallBack(
		    [&] {
			    if (!GUI::IsOpen())
				    return;

			    ImGui::PushFont(Menu::Font::g_DefaultFont);

			    ImGui::SetNextWindowSizeConstraints(ImVec2(720.0f, 460.0f), ImVec2(4000.0f, 4000.0f));
			    ImGui::SetNextWindowSize(ImVec2((*Pointers.ScreenResX / 1.7f), (*Pointers.ScreenResY / 1.65f)), ImGuiCond_Once);
			    if (ImGui::Begin("HorseMenu BR", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar))
			    {
				    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.06f, 0.16f, 0.07f, 1.00f));
				    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.06f, 0.16f, 0.07f, 1.00f));
				    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.06f, 0.16f, 0.07f, 1.00f));
				    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.38f, 0.96f, 0.20f, 1.00f));
				    ImGui::Button("HORSEMENU BR", ImVec2(130, 0));
				    ImGui::PopStyleColor(4);

				    UIManager::Draw();

				    ImGui::End();
			    }

			    ImGui::PopFont();
		    },
		    -1);
	}

	void Menu::SetupStyle()
	{
		ImGuiStyle& style = ImGui::GetStyle();

		// Tema Xbox Classic (preto carbon translucido + verde neon/esmeralda)
		style.Colors[ImGuiCol_Text]                  = ImVec4(0.92f, 0.98f, 0.92f, 1.00f);
		style.Colors[ImGuiCol_TextDisabled]          = ImVec4(0.42f, 0.52f, 0.43f, 1.00f);
		style.Colors[ImGuiCol_WindowBg]              = ImVec4(0.03f, 0.05f, 0.04f, 0.94f);
		style.Colors[ImGuiCol_ChildBg]               = ImVec4(0.06f, 0.09f, 0.07f, 0.95f);
		style.Colors[ImGuiCol_PopupBg]               = ImVec4(0.05f, 0.08f, 0.06f, 0.97f);
		style.Colors[ImGuiCol_Border]                = ImVec4(0.18f, 0.72f, 0.14f, 0.55f);
		style.Colors[ImGuiCol_BorderShadow]          = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
		style.Colors[ImGuiCol_FrameBg]               = ImVec4(0.08f, 0.13f, 0.09f, 1.00f);
		style.Colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.13f, 0.25f, 0.14f, 1.00f);
		style.Colors[ImGuiCol_FrameBgActive]         = ImVec4(0.18f, 0.45f, 0.16f, 1.00f);
		style.Colors[ImGuiCol_TitleBg]               = ImVec4(0.04f, 0.08f, 0.05f, 1.00f);
		style.Colors[ImGuiCol_TitleBgActive]         = ImVec4(0.08f, 0.22f, 0.09f, 1.00f);
		style.Colors[ImGuiCol_TitleBgCollapsed]      = ImVec4(0.03f, 0.05f, 0.04f, 0.75f);
		style.Colors[ImGuiCol_MenuBarBg]             = ImVec4(0.05f, 0.09f, 0.06f, 1.00f);
		style.Colors[ImGuiCol_ScrollbarBg]           = ImVec4(0.03f, 0.05f, 0.04f, 0.80f);
		style.Colors[ImGuiCol_ScrollbarGrab]         = ImVec4(0.15f, 0.48f, 0.13f, 0.85f);
		style.Colors[ImGuiCol_ScrollbarGrabHovered]  = ImVec4(0.24f, 0.70f, 0.18f, 0.95f);
		style.Colors[ImGuiCol_ScrollbarGrabActive]   = ImVec4(0.36f, 0.92f, 0.22f, 1.00f);
		style.Colors[ImGuiCol_CheckMark]             = ImVec4(0.38f, 0.96f, 0.20f, 1.00f);
		style.Colors[ImGuiCol_SliderGrab]            = ImVec4(0.24f, 0.78f, 0.16f, 1.00f);
		style.Colors[ImGuiCol_SliderGrabActive]      = ImVec4(0.40f, 0.98f, 0.22f, 1.00f);
		style.Colors[ImGuiCol_Button]                = ImVec4(0.09f, 0.17f, 0.10f, 1.00f);
		style.Colors[ImGuiCol_ButtonHovered]         = ImVec4(0.16f, 0.56f, 0.13f, 0.95f);
		style.Colors[ImGuiCol_ButtonActive]          = ImVec4(0.30f, 0.85f, 0.18f, 1.00f);
		style.Colors[ImGuiCol_Header]                = ImVec4(0.12f, 0.42f, 0.10f, 0.85f);
		style.Colors[ImGuiCol_HeaderHovered]         = ImVec4(0.18f, 0.62f, 0.14f, 0.95f);
		style.Colors[ImGuiCol_HeaderActive]          = ImVec4(0.30f, 0.86f, 0.18f, 1.00f);
		style.Colors[ImGuiCol_Separator]             = ImVec4(0.18f, 0.65f, 0.14f, 0.45f);
		style.Colors[ImGuiCol_SeparatorHovered]      = ImVec4(0.28f, 0.82f, 0.18f, 0.80f);
		style.Colors[ImGuiCol_SeparatorActive]       = ImVec4(0.38f, 0.96f, 0.22f, 1.00f);
		style.Colors[ImGuiCol_ResizeGrip]            = ImVec4(0.16f, 0.56f, 0.13f, 0.40f);
		style.Colors[ImGuiCol_ResizeGripHovered]     = ImVec4(0.26f, 0.78f, 0.18f, 0.80f);
		style.Colors[ImGuiCol_ResizeGripActive]      = ImVec4(0.38f, 0.96f, 0.22f, 1.00f);
		style.Colors[ImGuiCol_Tab]                   = ImVec4(0.07f, 0.14f, 0.08f, 0.90f);
		style.Colors[ImGuiCol_TabHovered]            = ImVec4(0.18f, 0.60f, 0.14f, 0.95f);
		style.Colors[ImGuiCol_TabActive]             = ImVec4(0.14f, 0.48f, 0.12f, 1.00f);
		style.Colors[ImGuiCol_TabUnfocused]          = ImVec4(0.05f, 0.10f, 0.06f, 1.00f);
		style.Colors[ImGuiCol_TabUnfocusedActive]    = ImVec4(0.10f, 0.28f, 0.10f, 1.00f);
		style.Colors[ImGuiCol_PlotLines]             = ImVec4(0.32f, 0.88f, 0.20f, 1.00f);
		style.Colors[ImGuiCol_PlotLinesHovered]      = ImVec4(0.50f, 1.00f, 0.35f, 1.00f);
		style.Colors[ImGuiCol_PlotHistogram]         = ImVec4(0.24f, 0.78f, 0.16f, 1.00f);
		style.Colors[ImGuiCol_PlotHistogramHovered]  = ImVec4(0.40f, 0.98f, 0.22f, 1.00f);
		style.Colors[ImGuiCol_TextSelectedBg]        = ImVec4(0.20f, 0.72f, 0.15f, 0.40f);
		style.Colors[ImGuiCol_DragDropTarget]        = ImVec4(0.38f, 0.96f, 0.20f, 1.00f);
		style.Colors[ImGuiCol_NavHighlight]          = ImVec4(0.34f, 0.90f, 0.20f, 1.00f);
		style.Colors[ImGuiCol_NavWindowingHighlight] = ImVec4(0.38f, 0.96f, 0.20f, 0.70f);
		style.Colors[ImGuiCol_NavWindowingDimBg]     = ImVec4(0.02f, 0.04f, 0.02f, 0.30f);
		style.Colors[ImGuiCol_ModalWindowDimBg]      = ImVec4(0.02f, 0.04f, 0.02f, 0.45f);

		// Acabamento estilo menu pago (bordas suaves e espacamento limpo)
		style.WindowRounding    = 8.0f;
		style.ChildRounding     = 6.0f;
		style.FrameRounding     = 5.0f;
		style.PopupRounding     = 6.0f;
		style.ScrollbarRounding = 6.0f;
		style.GrabRounding      = 5.0f;
		style.TabRounding       = 5.0f;
		style.WindowBorderSize  = 1.5f;
		style.ChildBorderSize   = 1.0f;
		style.FrameBorderSize   = 1.0f;
		style.WindowPadding     = ImVec2(12.0f, 12.0f);
		style.FramePadding      = ImVec2(8.0f, 5.0f);
		style.ItemSpacing       = ImVec2(8.0f, 6.0f);
		style.ScrollbarSize     = 12.0f;
	}

	void Menu::SetupFonts()
	{
		auto& IO = ImGui::GetIO();
		ImFontConfig FontCfg{};
		FontCfg.FontDataOwnedByAtlas = false;

		Menu::Font::g_DefaultFont = IO.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(Fonts::MainFont), sizeof(Fonts::MainFont), Menu::Font::g_DefaultFontSize, &FontCfg);
		Menu::Font::g_OptionsFont = IO.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(Fonts::MainFont), sizeof(Fonts::MainFont), Menu::Font::g_OptionsFontSize, &FontCfg);
		Menu::Font::g_ChildTitleFont = IO.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(Fonts::MainFont), sizeof(Fonts::MainFont), Menu::Font::g_ChildTitleFontSize, &FontCfg);
		Menu::Font::g_ChatFont = IO.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(Fonts::MainFont), sizeof(Fonts::MainFont), Menu::Font::g_ChatFontSize, &FontCfg);
		Menu::Font::g_OverlayFont = IO.Fonts->AddFontFromMemoryTTF(const_cast<std::uint8_t*>(Fonts::MainFont), sizeof(Fonts::MainFont), Menu::Font::g_OverlayFontSize, &FontCfg);
		UIManager::SetOptionsFont(Menu::Font::g_OptionsFont);
	}
}
