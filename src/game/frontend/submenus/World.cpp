#include "World.hpp"

#include "World/PedSpawner.hpp"
#include "World/Shows.hpp"
#include "World/Train.hpp"
#include "World/VehicleSpawner.hpp"
#include "World/Weather.hpp"
#include "core/commands/Commands.hpp"
#include "core/commands/HotkeySystem.hpp"
#include "core/commands/LoopedCommand.hpp"
#include "game/backend/FiberPool.hpp"
#include "game/backend/ScriptMgr.hpp"
#include "game/backend/Self.hpp"
#include "game/frontend/items/Items.hpp"
#include "game/rdr/Natives.hpp"
#include "game/rdr/Pools.hpp"

#include <cctype>
#include <game/rdr/Natives.hpp>
#include <rage/fwBasePool.hpp>
#include <rage/pools.hpp>
#include <vector>


namespace YimMenu::Submenus
{
	struct SpawnableProp
	{
		const char* label;
		const char* model;
	};

	static const SpawnableProp g_UsefulProps[] = {
	    {"[Fogueira] Fogueira Acesa (Media)", "p_campfire02x"},
	    {"[Fogueira] Fogueira Grande com Grelha", "p_campfirecombined01x"},
	    {"[Fogueira] Fogueira de Pedras", "p_campfire01x"},
	    {"[Fogueira] Fogueira Pequena", "p_campfire05x"},
	    {"[Luz] Lampiao Classico", "p_lantern04x"},
	    {"[Luz] Lampiao de Acampamento", "p_lantern05x"},
	    {"[Luz] Lampiao de Latao", "p_lantern07x"},
	    {"[Luz] Tocha de Chao", "p_torchpost01x"},
	    {"[Luz] Vela", "p_candle01x"},
	    {"[Acampamento] Barraca Simples", "p_ambtentscrub01b"},
	    {"[Acampamento] Barraca de Lona", "p_ambtentburlap01b"},
	    {"[Acampamento] Barraca Xadrez", "p_ambtentplaid01x"},
	    {"[Acampamento] Saco de Dormir Aberto", "p_bedrollopen01x"},
	    {"[Acampamento] Saco de Dormir Enrolado", "p_bedrollclosed01x"},
	    {"[Acampamento] Cama de Acampamento", "p_cot01x"},
	    {"[Acampamento] Pilha de Lenha", "p_woodpile01x"},
	    {"[Acampamento] Bule de Cafe", "p_coffeepot02x"},
	    {"[Acampamento] Chaleira", "p_kettle03x"},
	    {"[Moveis] Cadeira de Madeira", "p_chair02x"},
	    {"[Moveis] Cadeira Dobravel", "p_chairfolding02x"},
	    {"[Moveis] Banco de Tronco", "p_bench_log01x"},
	    {"[Moveis] Banco de Madeira", "p_bench03x"},
	    {"[Moveis] Mesa Rustica", "p_table04x"},
	    {"[Moveis] Caixa de Madeira", "p_crate03x"},
	    {"[Moveis] Barril de Madeira", "p_barrel04b"},
	    {"[Lazer] Violao", "p_guitar01x"},
	    {"[Lazer] Banjo", "p_banjo01x"},
	    {"[Lazer] Alvo de Tiro", "p_target01x"},
	    {"[Lazer] Poste de Amarrar Cavalo", "p_hitchingpost01x"},
	};

	static std::vector<Object> g_SpawnedObjects;

	static std::string ToLowerStr(std::string str)
	{
		for (char& c : str)
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return str;
	}

	static void SpawnCustomObject(const std::string& modelName)
	{
		FiberPool::Push([modelName] {
			Hash hash = MISC::GET_HASH_KEY(modelName.c_str());
			if (!STREAMING::IS_MODEL_VALID(hash))
				return;

			STREAMING::REQUEST_MODEL(hash, false);
			int tries = 0;
			while (!STREAMING::HAS_MODEL_LOADED(hash) && tries < 50)
			{
				ScriptMgr::Yield();
				tries++;
			}

			if (!STREAMING::HAS_MODEL_LOADED(hash))
				return;

			auto coords = Self::GetPed().GetPosition();
			Object obj  = OBJECT::CREATE_OBJECT(hash, coords.x + 2.0f, coords.y + 2.0f, coords.z, true, true, false, false, false);
			if (obj)
			{
				OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj, true);
				g_SpawnedObjects.push_back(obj);
			}

			STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(hash);
		});
	}

	static void DeleteLastSpawnedObject()
	{
		FiberPool::Push([] {
			while (!g_SpawnedObjects.empty())
			{
				Object obj = g_SpawnedObjects.back();
				g_SpawnedObjects.pop_back();
				if (ENTITY::DOES_ENTITY_EXIST(obj))
				{
					ENTITY::SET_ENTITY_AS_MISSION_ENTITY(obj, true, true);
					OBJECT::DELETE_OBJECT(&obj);
					break;
				}
			}
		});
	}

	static void DeleteAllSpawnedObjects()
	{
		FiberPool::Push([] {
			for (Object obj : g_SpawnedObjects)
			{
				if (ENTITY::DOES_ENTITY_EXIST(obj))
				{
					ENTITY::SET_ENTITY_AS_MISSION_ENTITY(obj, true, true);
					OBJECT::DELETE_OBJECT(&obj);
				}
			}
			g_SpawnedObjects.clear();
		});
	}

	void DisplayCurrentDate()
	{
		auto hours      = CLOCK::GET_CLOCK_HOURS();
		auto minutes    = CLOCK::GET_CLOCK_MINUTES();
		auto seconds    = CLOCK::GET_CLOCK_SECONDS();
		auto dayOfWeek  = CLOCK::GET_CLOCK_DAY_OF_WEEK();
		auto dayOfMonth = CLOCK::GET_CLOCK_DAY_OF_MONTH();
		auto month      = CLOCK::GET_CLOCK_MONTH();
		auto year       = CLOCK::GET_CLOCK_YEAR();

		const char* daysOfWeek[] = {"Domingo", "Segunda", "Terca", "Quarta", "Quinta", "Sexta", "Sabado"};
		const char* months[]     = {"Janeiro", "Fevereiro", "Marco", "Abril", "Maio", "Junho", "Julho", "Agosto", "Setembro", "Outubro", "Novembro", "Dezembro"};

		std::string dayOfWeekStr = daysOfWeek[dayOfWeek];
		std::string monthStr     = months[month];

		std::string dateString = std::format("{}, {} de {} de {}", dayOfWeekStr, dayOfMonth, monthStr, year);
		std::string time       = std::format("{:02}:{:02}:{:02}", hours, minutes, seconds);

		ImGui::Text("Data: %s", dateString.c_str());
		ImGui::Text("Hora: %s", time.c_str());
	}

	World::World() :
	    Submenu::Submenu("Mundo")
	{
		auto main    = std::make_shared<Category>("Principal");
		auto weather = std::make_shared<Category>("Clima");
		auto shows   = std::make_shared<Category>("Shows");
		auto time    = std::make_shared<Category>("Horario");


		time->AddItem(std::make_shared<ImGuiItem>([] {
			static int hour, minute, second;
			static bool freeze;

			DisplayCurrentDate();

			ImGui::SliderInt("Hora", &hour, 0, 23);
			ImGui::SliderInt("Minuto", &minute, 0, 59);
			ImGui::SliderInt("Segundo", &second, 0, 59);
			ImGui::Checkbox("Congelar Horario", &freeze);
			if (ImGui::Button("Alterar Horario"))
			{
				FiberPool::Push([] {
					ChangeTime(hour, minute, second, 0, freeze);
				});
			}
			ImGui::SameLine();
			if (ImGui::Button("Restaurar"))
			{
				FiberPool::Push([] {
					NETWORK::_NETWORK_CLEAR_CLOCK_OVERRIDE_OVERTIME(0);
				});
			}
		}));


		weather->AddItem(std::make_shared<ImGuiItem>([] {
			static const char* current_weather = WeatherTypes[0];
			if (ImGui::BeginCombo("Tipo de Clima", current_weather))
			{
				for (auto& weather_type : WeatherTypes)
				{
					bool is_selected = (current_weather == weather_type);
					if (ImGui::Selectable(weather_type, is_selected))
					{
						current_weather = weather_type;
						FiberPool::Push([=] {
							ChangeWeather(weather_type);
						});
					}
					if (is_selected)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}
			if (ImGui::Button("Restaurar Clima"))
			{
				FiberPool::Push([] {
					MISC::CLEAR_OVERRIDE_WEATHER();
				});
			}
		}));


		auto spawners            = std::make_shared<Category>("Spawners");
		auto objectSpawnerGroup  = std::make_shared<Group>("Spawner de Objetos");
		auto pedSpawnerGroup     = std::make_shared<Group>("Spawner de NPCs");
		auto vehicleSpawnerGroup = std::make_shared<Group>("Spawner de Veiculos");
		auto trainSpawnerGroup   = std::make_shared<Group>("Spawner de Trens");

		objectSpawnerGroup->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::PushID("objects"_J);
			static std::string searchBuffer;
			static std::string objModelBuffer = "p_campfire02x";
			static int selectedIndex          = 0;

			InputTextWithHint("##objsearch", "Pesquisar (ex: fogueira, barraca, banco...)", &searchBuffer).Draw();

			std::string searchLower = ToLowerStr(searchBuffer);
			if (ImGui::BeginListBox("##objcatalog", ImVec2(-1.0f, 165.0f)))
			{
				int count = static_cast<int>(sizeof(g_UsefulProps) / sizeof(g_UsefulProps[0]));
				for (int i = 0; i < count; i++)
				{
					std::string labelLower = ToLowerStr(g_UsefulProps[i].label);
					std::string modelLower = ToLowerStr(g_UsefulProps[i].model);

					if (!searchLower.empty() &&
					    labelLower.find(searchLower) == std::string::npos &&
					    modelLower.find(searchLower) == std::string::npos)
					{
						continue;
					}

					bool isSelected = (selectedIndex == i);
					if (ImGui::Selectable(g_UsefulProps[i].label, isSelected))
					{
						selectedIndex  = i;
						objModelBuffer = g_UsefulProps[i].model;
					}
					if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))
					{
						SpawnCustomObject(g_UsefulProps[i].model);
					}
				}
				ImGui::EndListBox();
			}

			ImGui::TextDisabled("Dica: clique 2x no item da lista ou digite um prop abaixo:");
			InputTextWithHint("##objmodel", "Codigo do prop (ex: p_campfire02x)", &objModelBuffer).Draw();

			if (ImGui::Button("Spawnar") && !objModelBuffer.empty())
			{
				SpawnCustomObject(objModelBuffer);
			}
			ImGui::SameLine();
			if (ImGui::Button("Remover Ultimo"))
			{
				DeleteLastSpawnedObject();
			}
			ImGui::SameLine();
			if (ImGui::Button("Limpar Meus"))
			{
				DeleteAllSpawnedObjects();
			}
			ImGui::PopID();
		}));

		pedSpawnerGroup->AddItem(std::make_shared<ImGuiItem>([] {
			RenderPedSpawnerMenu();
		}));

		vehicleSpawnerGroup->AddItem(std::make_shared<ImGuiItem>([] {
			RenderVehicleSpawnerMenu();
		}));

		trainSpawnerGroup->AddItem(std::make_shared<ImGuiItem>([] {
			RenderTrainsMenu();
		}));

		spawners->AddItem(objectSpawnerGroup);
		spawners->AddItem(pedSpawnerGroup);
		spawners->AddItem(vehicleSpawnerGroup);
		spawners->AddItem(trainSpawnerGroup);

		auto poolCounter = std::make_shared<ImGuiItem>([] {
			if (GetPedPool())
				ImGui::Text("%s",
				    std::format("NPCs: {}/{}", GetPedPool()->m_Size - GetPedPool()->GetNumFreeSlots(), GetPedPool()->m_Size)
				        .data());
			if (GetVehiclePool())
				ImGui::Text("%s",
				    std::format("Veiculos: {}/{}",
				        GetVehiclePool()->m_Size - GetVehiclePool()->GetNumFreeSlots(),
				        GetVehiclePool()->m_Size)
				        .data());
			if (GetObjectPool())
				ImGui::Text("%s",
				    std::format("Objetos: {}/{}",
				        GetObjectPool()->m_Size - GetObjectPool()->GetNumFreeSlots(),
				        GetObjectPool()->m_Size)
				        .data());
		});

		auto killPeds = std::make_shared<Group>("Eliminar", 1);
		killPeds->AddItem(std::make_shared<CommandItem>("killallpeds"_J));
		killPeds->AddItem(std::make_shared<CommandItem>("killallenemies"_J));
		auto deleteOpts = std::make_shared<Group>("Deletar", 1);
		deleteOpts->AddItem(std::make_shared<CommandItem>("delpeds"_J));
		deleteOpts->AddItem(std::make_shared<CommandItem>("delvehs"_J));
		deleteOpts->AddItem(std::make_shared<CommandItem>("delobjs"_J));
		auto bringOpts = std::make_shared<Group>("Trazer", 1);
		bringOpts->AddItem(std::make_shared<CommandItem>("bringpeds"_J));
		bringOpts->AddItem(std::make_shared<CommandItem>("bringvehs"_J));
		bringOpts->AddItem(std::make_shared<CommandItem>("bringobjs"_J));
		auto minigames = std::make_shared<Group>("Minigames", 1);
		minigames->AddItem(std::make_shared<BoolCommandItem>("undeadnightmare"_J));
		minigames->AddItem(std::make_shared<ConditionalItem>("undeadnightmare"_J, std::make_shared<BoolCommandItem>("zombieslogging"_J)));
		minigames->AddItem(std::make_shared<ConditionalItem>("undeadnightmare"_J, std::make_shared<BoolCommandItem>("hardmode"_J)));
		auto misc = std::make_shared<Group>("Extras");
		misc->AddItem(std::make_shared<BoolCommandItem>("disableguardzones"_J));
		auto eventOverride = std::make_shared<Group>("", 1);
		eventOverride->AddItem(std::make_shared<BoolCommandItem>("eventoverrideenabled"_J));
		eventOverride->AddItem(std::make_shared<ConditionalItem>("eventoverrideenabled"_J, std::make_shared<ListCommandItem>("eventoverride"_J)));
		misc->AddItem(std::move(eventOverride));
		misc->AddItem(std::make_shared<CommandItem>("mapeditor"_J));

		main->AddItem(std::move(poolCounter));
		main->AddItem(std::move(killPeds));
		main->AddItem(std::move(deleteOpts));
		main->AddItem(std::move(bringOpts));
		main->AddItem(std::move(minigames));
		main->AddItem(std::move(misc));


		shows->AddItem(std::make_shared<ImGuiItem>([] {
			RenderShowsMenu();
		}));


		AddCategory(std::move(main));
		AddCategory(std::move(weather));
		AddCategory(std::move(spawners));
		AddCategory(std::move(shows));
		AddCategory(std::move(time));
	}

}
