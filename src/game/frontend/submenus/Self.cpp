#include "Self.hpp"

#include "core/commands/BoolCommand.hpp"
#include "core/commands/Commands.hpp"
#include "core/commands/IntCommand.hpp"
#include "game/backend/FiberPool.hpp"
#include "game/backend/Players.hpp"
#include "game/backend/ScriptMgr.hpp"
#include "game/backend/Self.hpp"
#include "game/features/Features.hpp"
#include "game/frontend/items/Items.hpp"
#include "game/rdr/Natives.hpp"
#include "game/rdr/data/Emotes.hpp"
#include "util/Rewards.hpp"

#include <map>


namespace YimMenu::Features
{
	BoolCommand _RecoveryEnabled("recoveryenabled", "Recuperacao Ativada", "Ativa os recursos da aba de recuperacao");
}

namespace YimMenu::Submenus
{
	void RenderAnimationsCategory()
	{
		static std::string anim, dict;
		InputTextWithHint("Dicionario", "Digite o nome do dicionario", &dict).Draw();
		InputTextWithHint("Animacao", "Digite o nome da animacao", &anim).Draw();

		if (ImGui::Button("Executar Animacao"))
		{
			FiberPool::Push([=] {
				for (int i = 0; i < 250; i++)
				{
					if (dict.empty() || anim.empty())
						break;

					if (STREAMING::HAS_ANIM_DICT_LOADED(dict.c_str()))
						break;

					STREAMING::REQUEST_ANIM_DICT(dict.c_str());
					ScriptMgr::Yield();
				}

				TASK::TASK_PLAY_ANIM(YimMenu::Self::GetPed().GetHandle(), dict.c_str(), anim.c_str(), 8.0f, -8.0f, -1, 0, 0, false, false, false, "", 0);
			});
		}

		ImGui::Separator();

		ImGui::Text("Categoria de Emote");
		if (ImGui::BeginCombo("##Emote Category", Emote::emoteCategories[Emote::selectedEmoteCategoryIndex]))
		{
			for (int i = 0; i < Emote::numCategories; i++)
			{
				bool isSelected = (i == Emote::selectedEmoteCategoryIndex);
				if (ImGui::Selectable(Emote::emoteCategories[i], isSelected))
				{
					Emote::selectedEmoteCategoryIndex = i;
					Emote::selectedEmoteMemberIndex   = 0;
				}
				if (isSelected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}
			ImGui::EndCombo();
		}

		ImGui::Text("Emote");
		if (ImGui::BeginCombo("##Emote",
		        Emote::emoteCategoryMembers[Emote::selectedEmoteCategoryIndex][Emote::selectedEmoteMemberIndex].name))
		{
			for (int i = 0; i < Emote::maxEmotesPerCategory; i++)
			{
				const auto& emote = Emote::emoteCategoryMembers[Emote::selectedEmoteCategoryIndex][i];
				if (emote.name == nullptr)
					break;
				bool isSelected = (i == Emote::selectedEmoteMemberIndex);
				if (ImGui::Selectable(emote.name, isSelected))
				{
					Emote::selectedEmoteMemberIndex = i;
				}
				if (isSelected)
				{
					ImGui::SetItemDefaultFocus();
				}
			}
			ImGui::EndCombo();
		}

		if (ImGui::Button("Executar Emote"))
		{
			if (*Pointers.IsSessionStarted)
			{
				FiberPool::Push([=] {
					int selectedCategoryIndex = Emote::selectedEmoteCategoryIndex;
					int selectedEmoteIndex    = Emote::selectedEmoteMemberIndex;
					const Emote::EmoteItemData& selectedEmote = Emote::emoteCategoryMembers[selectedCategoryIndex][selectedEmoteIndex];

					TASK::TASK_PLAY_EMOTE_WITH_HASH(YimMenu::Self::GetPed().GetHandle(),
					    static_cast<int>(selectedEmote.type),
					    EMOTE_PM_FULLBODY,
					    static_cast<Hash>(selectedEmote.hash),
					    false,
					    false,
					    false,
					    false,
					    false);
				});
			}
		}

		ImGui::SameLine();
		if (ImGui::Button("Parar Animacao"))
		{
			FiberPool::Push([=] {
				TASK::CLEAR_PED_TASKS(YimMenu::Self::GetPed().GetHandle(), true, false);
			});
		}
	}

	Self::Self() :
	    Submenu::Submenu("Jogador")
	{
		auto main          = std::make_shared<Category>("Principal");
		auto globalsGroup  = std::make_shared<Group>("Geral", 14);
		auto movementGroup = std::make_shared<Group>("Movimento");
		auto toolsGroup    = std::make_shared<Group>("Ferramentas");

		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("godmode"_J, "Modo Deus (Imortal)"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("neverwanted"_J, "Nunca Procurado"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("invis"_J, "Invisivel"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("offtheradar"_J, "Fora do Radar"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("noragdoll"_J, "Sem Quedas (No Ragdoll)"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("antiafk"_J, "Anti-AFK"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("keepbarsfilled"_J, "Manter Barras Cheias"));
		globalsGroup->AddItem(std::make_shared<ConditionalItem>("keepbarsfilled"_J, std::make_shared<BoolCommandItem>("keepdeadeyefilled"_J, "Olhos da Morte Cheio")));
		globalsGroup->AddItem(std::make_shared<ConditionalItem>("keepbarsfilled"_J, std::make_shared<BoolCommandItem>("keepstaminafilled"_J, "Folego Cheio")));
		globalsGroup->AddItem(std::make_shared<ConditionalItem>("keepbarsfilled"_J, std::make_shared<BoolCommandItem>("keephealthfilled"_J, "Vida Cheia")));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("keepcoresfilled"_J, "Manter Nucleos Cheios"));
		globalsGroup->AddItem(std::make_shared<ConditionalItem>("keepcoresfilled"_J, std::make_shared<BoolCommandItem>("keepdeadeyecorefilled"_J, "Nucleo Olhos da Morte")));
		globalsGroup->AddItem(std::make_shared<ConditionalItem>("keepcoresfilled"_J, std::make_shared<BoolCommandItem>("keepstaminacorefilled"_J, "Nucleo Folego")));
		globalsGroup->AddItem(std::make_shared<ConditionalItem>("keepcoresfilled"_J, std::make_shared<BoolCommandItem>("keephealthcorefilled"_J, "Nucleo Vida")));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("keepclean"_J, "Manter Personagem Limpo"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("antilasso"_J, "Anti-Laco"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("antihogtie"_J, "Anti-Amarramento"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("antimelee"_J, "Anti-Corpo a Corpo"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("drunk"_J, "Modo Bebado"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("superpunch"_J, "Super Soco"));
		globalsGroup->AddItem(std::make_shared<BoolCommandItem>("quickskin"_J, "Esfolar Rapido"));

		toolsGroup->AddItem(std::make_shared<CommandItem>("suicide"_J, "Suicidio"));
		toolsGroup->AddItem(std::make_shared<CommandItem>("clearcrimes"_J, "Limpar Crimes"));

		toolsGroup->AddItem(std::make_shared<BoolCommandItem>("npcignore"_J, "NPCs Ignoram Voce"));
		toolsGroup->AddItem(std::make_shared<BoolCommandItem>("eagleeye"_J, "Olhos de Aguia Infinito"));

		toolsGroup->AddItem(std::make_shared<BoolCommandItem>("overridewhistle"_J, "Personalizar Assobio"));
		toolsGroup->AddItem(std::make_shared<ConditionalItem>("overridewhistle"_J, std::make_shared<FloatCommandItem>("whistlepitch"_J, "Tom")));
		toolsGroup->AddItem(std::make_shared<ConditionalItem>("overridewhistle"_J, std::make_shared<FloatCommandItem>("whistleclarity"_J, "Clareza")));
		toolsGroup->AddItem(std::make_shared<ConditionalItem>("overridewhistle"_J, std::make_shared<FloatCommandItem>("whistleshape"_J, "Formato")));

		static float playerScale = 1;
		toolsGroup->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::Text("Escala do Personagem");
			ImGui::SetNextItemWidth(100.0f);
			if (ImGui::InputFloat("##playerscale", &playerScale))
				FiberPool::Push([] {
					YimMenu::Self::GetPed().SetScale(playerScale);
				});
		}));

		movementGroup->AddItem(std::make_shared<BoolCommandItem>("climbsteepslopes"_J, "Escalar Morros Ingrimes"));
		movementGroup->AddItem(std::make_shared<BoolCommandItem>("superjump"_J, "Super Pulo"));
		movementGroup->AddItem(std::make_shared<BoolCommandItem>("superrun"_J, "Super Corrida"));
		movementGroup->AddItem(std::make_shared<BoolCommandItem>("noclip"_J, "Atravessar Paredes (NoClip)"));
		movementGroup->AddItem(std::make_shared<ConditionalItem>("noclip"_J, std::make_shared<FloatCommandItem>("noclipspeed"_J, "Velocidade NoClip")));
		movementGroup->AddItem(std::make_shared<BoolCommandItem>("freecam"_J, "Camera Livre (FreeCam)"));
		movementGroup->AddItem(std::make_shared<ConditionalItem>("freecam"_J, std::make_shared<FloatCommandItem>("freecamspeed"_J, "Velocidade FreeCam")));

		main->AddItem(globalsGroup);
		main->AddItem(toolsGroup);
		main->AddItem(movementGroup);
		AddCategory(std::move(main));

		auto weapons             = std::make_shared<Category>("Armas");
		auto weaponsGlobalsGroup = std::make_shared<Group>("Geral");

		weaponsGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("infiniteammo"_J, "Municao Infinita"));
		weaponsGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("infiniteclip"_J, "Pente Infinito"));
		weaponsGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("nospread"_J, "Sem Dispersao"));
		weaponsGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("autocock"_J, "Engatilhar Automatico"));
		weaponsGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("keepgunsclean"_J, "Manter Armas Limpas"));

		weapons->AddItem(weaponsGlobalsGroup);
		AddCategory(std::move(weapons));

		auto horse             = std::make_shared<Category>("Cavalo");
		auto horseGlobalsGroup = std::make_shared<Group>("Geral");
		horseGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("horsegodmode"_J, "Cavalo Imortal"));
		horseGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("horsenoragdoll"_J, "Cavalo Sem Quedas"));
		horseGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("horsesuperrun"_J, "Super Corrida do Cavalo"));
		horseGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("keephorseclean"_J, "Manter Cavalo Limpo"));
		horseGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("horseclimbsteepslopes"_J, "Cavalo Escala Morros"));
		horseGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("keephorsebarsfilled"_J, "Barras do Cavalo Cheias"));
		horseGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("keephorsecoresfilled"_J, "Nucleos do Cavalo Cheios"));
		horseGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("keephorseagitationlow"_J, "Cavalo Sempre Calmo"));
		horseGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("flaminghooves"_J, "Cascos em Chamas"));
		horseGlobalsGroup->AddItem(std::make_shared<CommandItem>("tpmounttoself"_J, "Trazer Cavalo ate Voce"));
		static float horseScale = 1;
		horseGlobalsGroup->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::Text("Escala do Cavalo");
			ImGui::SetNextItemWidth(100.0f);
			if (ImGui::InputFloat("##horsescale", &horseScale))
				FiberPool::Push([] {
					YimMenu::Self::GetMount().SetScale(horseScale);
				});
		}));
		horse->AddItem(horseGlobalsGroup);
		AddCategory(std::move(horse));

		auto vehicle             = std::make_shared<Category>("Veiculo");
		auto vehicleGlobalsGroup = std::make_shared<Group>("Geral");
		auto vehicleFunGroup     = std::make_shared<Group>("Diversao");

		vehicleGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("vehiclegodmode"_J, "Veiculo Indestrutivel"));
		vehicleGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("vehiclenodetach"_J, "Nao Soltar Cavalos"));
		vehicleGlobalsGroup->AddItem(std::make_shared<BoolCommandItem>("flaminghoovesdraft"_J, "Cascos em Chamas (Carroca)"));
		vehicleGlobalsGroup->AddItem(std::make_shared<CommandItem>("repairvehicle"_J, "Reparar Veiculo"));

		vehicleFunGroup->AddItem(std::make_shared<BoolCommandItem>("superdrive"_J, "Super Velocidade"));
		vehicleFunGroup->AddItem(std::make_shared<ConditionalItem>("superdrive"_J, std::make_shared<BoolCommandItem>("superdrivedirectional"_J, "Direcional")));
		vehicleFunGroup->AddItem(std::make_shared<ConditionalItem>("superdrive"_J, std::make_shared<IntCommandItem>("superdriveforce"_J, "Forca")));
		vehicleFunGroup->AddItem(std::make_shared<BoolCommandItem>("superbrake"_J, "Super Freio"));
		vehicle->AddItem(vehicleGlobalsGroup);
		vehicle->AddItem(vehicleFunGroup);
		AddCategory(std::move(vehicle));

		auto animations = std::make_shared<Category>("Animacoes");

		animations->AddItem(std::make_shared<ImGuiItem>([] {
			RenderAnimationsCategory();
		}));

		AddCategory(std::move(animations));
	}
}
