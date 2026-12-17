#include "Debug.hpp"

#include "Debug/Globals.hpp"
#include "Debug/Locals.hpp"
#include "Debug/Scripts.hpp"
#include "core/commands/BoolCommand.hpp"
#include "core/filemgr/FileMgr.hpp"
#include "game/backend/FiberPool.hpp"
#include "game/backend/NativeHooks.hpp"
#include "game/backend/Self.hpp"
#include "game/frontend/items/Items.hpp"
#include "game/rdr/Natives.hpp"
#include "game/rdr/Object.hpp"

namespace YimMenu::Features
{
	BoolCommand _LogScriptLaunches("logscriptlaunches", "Log Script Launches", "Log script launches");
}

namespace YimMenu::Submenus
{
	Debug::Debug() :
	    Submenu::Submenu("Depuracao")
	{
		AddCategory(BuildGlobalsMenu());
		AddCategory(BuildLocalsMenu());
		AddCategory(BuildScriptsMenu());

		auto debug = std::make_shared<Category>("Logs/Extras");

		debug->AddItem(std::make_shared<BoolCommandItem>("logclones"_J, "Logar Clones Recebidos"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logoutgoingclones"_J, "Logar Clones Enviados"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logevents"_J, "Logar Eventos de Rede"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logtses"_J, "Logar Eventos de Script"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logmetrics"_J, "Logar Metricas"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logpackets"_J, "Logar Pacotes"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logforwardpackets"_J, "Logar Pacotes Forward"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logterminuspackets"_J, "Logar Pacotes Terminus"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logunpackedpackets"_J, "Logar Pacotes Desempacotados"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logendpointupdates"_J, "Logar Atualizacoes de Endpoint"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logpresenceevents"_J, "Logar Eventos de Presenca"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logpostmessage"_J, "Logar PostMessage"));
		debug->AddItem(std::make_shared<BoolCommandItem>("logservermessages"_J, "Logar Mensagens do Servidor"));
		//debug->AddItem(std::make_shared<BoolCommandItem>("logscriptlaunches"_J));

		debug->AddItem(std::make_shared<BoolCommandItem>("betterentitycheck"_J, "Verificacao Melhorada de Entidades"));
		debug->AddItem(std::make_shared<CommandItem>("chathelper"_J, "Auxiliar de Chat"));
		debug->AddItem(std::make_shared<CommandItem>("clearchat"_J, "Limpar Chat"));
		debug->AddItem(std::make_shared<ImGuiItem>([] {
			if (ImGui::Button("Voltar a Tela de Carregamento"))
			{
				FiberPool::Push([] {
					SCRIPTS::BAIL_TO_LANDING_PAGE(0);
				});
			}

			static char object_model[255]{};
			ImGui::InputText("Modelo do Objeto", object_model, sizeof(object_model));
			if (ImGui::Button("Criar"))
			{
				FiberPool::Push([] {
					Object::Create(Joaat(object_model), Self::GetPed().GetPosition());
				});
			}
			static char music_event[255]{};
			ImGui::InputText("Evento de Musica", music_event, sizeof(music_event));
			if (ImGui::Button("Tocar"))
			{
				FiberPool::Push([] {
					AUDIO::PREPARE_MUSIC_EVENT(music_event);
					AUDIO::TRIGGER_MUSIC_EVENT(music_event);
				});
			}
			ImGui::SameLine();
			if (ImGui::Button("Parar##music"))
			{
				FiberPool::Push([] {
					AUDIO::TRIGGER_MUSIC_EVENT("MC_MUSIC_STOP");
				});
			}
			static int mflag = 0;
			ImGui::InputInt("Estado de Motivacao", &mflag);
			if (ImGui::Button("Forcar"))
			{
				FiberPool::Push([] {
					Self::GetPed().SetMotivation(static_cast<MotivationState>(mflag), 99999.0f);
					PED::_SET_PED_MOTIVATION_STATE_OVERRIDE(Self::GetPed().GetHandle(), mflag, true);
				});
			}
			ImGui::SameLine();
			if (ImGui::Button("Parar##motiv"))
			{
				FiberPool::Push([] {
					Self::GetPed().SetMotivation(static_cast<MotivationState>(mflag), 0.0f);
					PED::_SET_PED_MOTIVATION_STATE_OVERRIDE(Self::GetPed().GetHandle(), mflag, false);
				});
			}
		}));
		AddCategory(std::move(debug));
	}
}
