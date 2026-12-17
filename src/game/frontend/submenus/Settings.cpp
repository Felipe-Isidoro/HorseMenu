#include "settings.hpp"

#include "core/commands/Commands.hpp"
#include "core/commands/HotkeySystem.hpp"
#include "core/commands/LoopedCommand.hpp"
#include "game/backend/Self.hpp"
#include "game/features/Features.hpp"
#include "game/frontend/items/Items.hpp"

namespace YimMenu::Submenus
{
	static void Hotkeys()
	{
		ImGui::BulletText("Segure o clique no nome do comando para alterar o atalho");
		ImGui::BulletText("Pressione qualquer tecla ja registrada para remover");

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Spacing();

		for (auto& [Hash, Command] : Commands::GetCommands())
		{
			ImGui::PushID(Hash);

			if (g_HotkeySystem.m_CommandHotkeys.find(Hash) != g_HotkeySystem.m_CommandHotkeys.end())
				HotkeySetter(Hash).Draw();

			ImGui::Spacing();

			ImGui::PopID();
		}
	};

	Settings::Settings() :
	    Submenu::Submenu("Configuracoes")
	{
		auto hotkeys           = std::make_shared<Category>("Atalhos");
		auto gui               = std::make_shared<Category>("Interface");
		auto protections       = std::make_shared<Category>("Protecoes");
		auto syncGroup         = std::make_shared<Group>("Sincronizacao", 10);
		auto networkEventGroup = std::make_shared<Group>("Eventos de Rede", 12);
		auto scriptEventGroup  = std::make_shared<Group>("Eventos de Script", 12);
		auto playerEsp         = std::make_shared<Group>("ESP de Jogadores", 10);
		auto pedEsp            = std::make_shared<Group>("ESP de NPCs", 10);
		auto overlay           = std::make_shared<Group>("Sobreposicao");
		auto context           = std::make_shared<Group>("Menu de Contexto");
		auto misc              = std::make_shared<Group>("Extras");

		hotkeys->AddItem(std::make_shared<ImGuiItem>(Hotkeys));

		// Jogadores
		playerEsp->AddItem(std::make_shared<BoolCommandItem>("espdrawplayers"_J, "Mostrar Jogadores"));
		playerEsp->AddItem(std::make_shared<ConditionalItem>("espdrawplayers"_J, std::make_shared<BoolCommandItem>("espdrawdeadplayers"_J, "Mostrar Mortos")));

		playerEsp->AddItem(std::make_shared<ConditionalItem>("espdrawplayers"_J, std::make_shared<BoolCommandItem>("espnameplayers"_J, "Nome do Jogador")));
		playerEsp->AddItem(std::make_shared<ConditionalItem>("espdrawplayers"_J, std::make_shared<ColorCommandItem>("namecolorplayers"_J)));

		playerEsp->AddItem(std::make_shared<ConditionalItem>("espdrawplayers"_J, std::make_shared<BoolCommandItem>("espdistanceplayers"_J, "Distancia")));

		playerEsp->AddItem(std::make_shared<ConditionalItem>("espdrawplayers"_J, std::make_shared<BoolCommandItem>("espskeletonplayers"_J, "Esqueleto")));
		playerEsp->AddItem(std::make_shared<ConditionalItem>("espdrawplayers"_J, std::make_shared<ColorCommandItem>("skeletoncolorplayers"_J)));

		// NPCs
		pedEsp->AddItem(std::make_shared<BoolCommandItem>("espdrawpeds"_J, "Mostrar NPCs"));
		pedEsp->AddItem(std::make_shared<ConditionalItem>("espdrawpeds"_J, std::make_shared<BoolCommandItem>("espdrawdeadpeds"_J, "Mostrar Mortos")));

		pedEsp->AddItem(std::make_shared<ConditionalItem>("espdrawpeds"_J, std::make_shared<BoolCommandItem>("espmodelspeds"_J, "Hashes de NPC")));
		pedEsp->AddItem(std::make_shared<ConditionalItem>("espdrawpeds"_J, std::make_shared<ColorCommandItem>("hashcolorpeds"_J)));

		pedEsp->AddItem(std::make_shared<ConditionalItem>("espdrawpeds"_J, std::make_shared<BoolCommandItem>("espnetinfopeds"_J, "Info de Rede (NPC)")));
		pedEsp->AddItem(std::make_shared<ConditionalItem>("espdrawpeds"_J, std::make_shared<BoolCommandItem>("espscriptinfopeds"_J, "Info de Script (NPC)")));

		pedEsp->AddItem(std::make_shared<ConditionalItem>("espdrawpeds"_J, std::make_shared<BoolCommandItem>("espdistancepeds"_J, "Distancia (NPC)")));

		pedEsp->AddItem(std::make_shared<ConditionalItem>("espdrawpeds"_J, std::make_shared<BoolCommandItem>("espskeletonpeds"_J, "Esqueleto (NPC)")));
		pedEsp->AddItem(std::make_shared<ConditionalItem>("espdrawpeds"_J, std::make_shared<ColorCommandItem>("skeletoncolorpeds"_J)));

		pedEsp->AddItem(std::make_shared<ConditionalItem>("espdrawpeds"_J, std::make_shared<BoolCommandItem>("espskeletonhorse"_J, "Esqueleto (Cavalo)")));
		pedEsp->AddItem(std::make_shared<ConditionalItem>("espdrawpeds"_J, std::make_shared<ColorCommandItem>("skeletoncolorhorse"_J)));

		overlay->AddItem(std::make_shared<BoolCommandItem>("overlay"_J, "Ativar Sobreposicao"));
		overlay->AddItem(std::make_shared<ConditionalItem>("overlay"_J, std::make_shared<BoolCommandItem>("overlayfps"_J, "Mostrar FPS")));

		context->AddItem(std::make_shared<BoolCommandItem>("ctxmenu"_J, "Ativar Menu de Contexto"));
		context->AddItem(std::make_shared<ConditionalItem>("ctxmenu"_J, std::make_shared<BoolCommandItem>("ctxmenuplayers"_J, "Jogadores")));
		context->AddItem(std::make_shared<ConditionalItem>("ctxmenu"_J, std::make_shared<BoolCommandItem>("ctxmenupeds"_J, "NPCs")));
		context->AddItem(std::make_shared<ConditionalItem>("ctxmenu"_J, std::make_shared<BoolCommandItem>("ctxmenuvehicles"_J, "Veiculos")));
		context->AddItem(std::make_shared<ConditionalItem>("ctxmenu"_J, std::make_shared<BoolCommandItem>("ctxmenuobjects"_J, "Objetos")));

		syncGroup->AddItem(std::make_shared<BoolCommandItem>("autoquarantine"_J, "Quarentena Automatica de Atacantes"));
		syncGroup->AddItem(std::make_shared<BoolCommandItem>("autoghostattackers"_J, "Modo Fantasma Auto em Atacantes"));
		syncGroup->AddItem(std::make_shared<BoolCommandItem>("blockspectate"_J, "Bloquear Espectador"));
		syncGroup->AddItem(std::make_shared<BoolCommandItem>("blockspectatesession"_J, "Bloquear Espectador de Sessao"));
		syncGroup->AddItem(std::make_shared<BoolCommandItem>("blockattach"_J, "Bloquear Objetos Anexados"));
		syncGroup->AddItem(std::make_shared<BoolCommandItem>("blockvehflood"_J, "Bloquear Spam de Veiculos"));
		syncGroup->AddItem(std::make_shared<BoolCommandItem>("blockentityflood"_J, "Bloquear Spam de Entidades"));
		syncGroup->AddItem(std::make_shared<BoolCommandItem>("blockcloneflood"_J, "Bloquear Flood de Clones"));
		syncGroup->AddItem(std::make_shared<BoolCommandItem>("blockghostpeds"_J, "Bloquear NPCs Fantasma"));

		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockexplosions"_J, "Bloquear Explosoes"));
		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockfire"_J, "Bloquear Fogo e Raios"));
		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockptfx"_J, "Bloquear Efeitos (PTFX)"));
		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockclearpedtasks"_J, "Bloquear Limpar Acoes"));
		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockforcedtasks"_J, "Bloquear Ragdoll / Laco / Boleadeira"));
		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockcontrolhijack"_J, "Proteger Controle (Cavalo/Veiculo)"));
		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockwantedevents"_J, "Bloquear Procurado Remoto"));
		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockscriptcommand"_J, "Bloquear Comandos de Script"));
		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockeventflood"_J, "Bloquear Flood de Eventos"));
		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockpresenceabuse"_J, "Bloquear Abuso de Presenca"));
		networkEventGroup->AddItem(std::make_shared<BoolCommandItem>("userelaycxns"_J, "Usar Conexoes Relay (Anti-Kick)"));

		scriptEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockhonormanipulation"_J, "Bloquear Alteracao de Honra"));
		scriptEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockdefensive"_J, "Bloquear Defensivo Forcado"));
		scriptEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockoffensive"_J, "Bloquear Ofensivo Forcado"));
		scriptEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockpresscharges"_J, "Bloquear Denuncia Forcada"));
		scriptEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockstartparlay"_J, "Bloquear Iniciar Tregua"));
		scriptEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockendparlay"_J, "Bloquear Encerrar Tregua"));
		scriptEventGroup->AddItem(std::make_shared<BoolCommandItem>("blocktickerspam"_J, "Bloquear Spam de Notificacoes"));
		scriptEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockstableevents"_J, "Bloquear Bugs de Estabulo"));
		scriptEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockkickfrommissionlobby"_J, "Bloquear Kick de Missao"));
		scriptEventGroup->AddItem(std::make_shared<BoolCommandItem>("blockscripteventflood"_J, "Bloquear Flood de Scripts"));

		gui->AddItem(playerEsp);
		gui->AddItem(pedEsp);
		gui->AddItem(overlay);
		gui->AddItem(context);
		gui->AddItem(misc);

		protections->AddItem(syncGroup);
		protections->AddItem(networkEventGroup);
		protections->AddItem(scriptEventGroup);
		AddCategory(std::move(hotkeys));
		AddCategory(std::move(gui));
		AddCategory(std::move(protections));
	}
}
