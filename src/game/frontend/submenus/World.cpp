#include "World.hpp"

#include "World/PedSpawner.hpp"
#include "World/Shows.hpp"
#include "World/Train.hpp"
#include "World/VehicleSpawner.hpp"
#include "World/Weather.hpp"
#include "core/commands/Commands.hpp"
#include "core/commands/HotkeySystem.hpp"
#include "core/commands/LoopedCommand.hpp"
#include "core/frontend/Notifications.hpp"
#include "game/backend/FiberPool.hpp"
#include "game/backend/ScriptMgr.hpp"
#include "game/backend/Self.hpp"
#include "game/frontend/items/Items.hpp"
#include "game/rdr/Entity.hpp"
#include "game/rdr/Natives.hpp"
#include "game/rdr/Pools.hpp"
#include "game/rdr/Vehicle.hpp"
#include "util/Joaat.hpp"

#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <mutex>
#include <rage/fwBasePool.hpp>
#include <rage/pools.hpp>
#include <random>
#include <string>
#include <vector>

namespace YimMenu::Submenus
{
	struct SpawnableProp
	{
		const char* label;
		const char* model;
	};

	struct SpawnedObjectEntry
	{
		::Object handle;
		std::string name;
		bool frozen;
	};

	struct SpawnableBoat
	{
		const char* label;
		const char* model;
	};

	struct SpawnedBoatEntry
	{
		YimMenu::Entity entity;
		std::string name;
		bool anchored;
	};

	struct SpawnableArtillery
	{
		const char* label;
		const char* model;
	};

	struct SpawnedArtilleryEntry
	{
		YimMenu::Entity entity;
		std::string name;
		bool frozen;
	};

	struct RpScenarioEntry
	{
		const char* label;
		const char* scenario;
	};

	struct RosterPedEntry
	{
		const char* label;
		const char* model;
		const char* defaultWeapon;
	};

	struct HorseChoiceEntry
	{
		const char* label;
		const char* model;
	};

	struct GangMemberEntry
	{
		::Ped ped;
		::Ped horse;
		std::string name;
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

	static const SpawnableBoat g_UsefulBoats[] = {
	    {"Barco a Remo do Pantano (Pesca)", "rowboatSwamp"},
	    {"Esquife (Skiff - Passeio)", "skiff"},
	    {"Barco a Remo (Bote Apoio)", "rowboat"},
	    {"Piroga (Bote Apoio)", "pirogue"},
	    {"Piroga 2", "pirogue2"},
	    {"Barco a Remo do Pantano 2", "rowboatSwamp02"},
	    {"Canoa Classica", "canoe"},
	    {"Canoa de Tronco", "canoeTreeTrunk"},
	    {"Barco de Quilha (Keelboat)", "keelboat"},
	    {"Barco a Vapor (Cenario)", "boatsteam02x"},
	    {"Barco a Turbina", "turbineboat"},
	};

	static const SpawnableArtillery g_UsefulArtillery[] = {
	    {"Metralhadora Gatling (Tripe)", "gatling_gun"},
	    {"Metralhadora Maxim (Tripe)", "gatlingMaxim02"},
	    {"Canhao de Retrocarga", "breach_cannon"},
	    {"Canhao Hotchkiss", "hotchkiss_cannon"},
	    {"Carroca de Guerra (Gatling)", "warwagon2"},
	    {"Carroca Blindada (Maxim)", "wagonarmoured01x"},
	};

	static const RpScenarioEntry g_InstrumentScenarios[] = {
	    {"Violao (Cadeira/RP)", "PROP_HUMAN_SEAT_CHAIR_GUITAR"},
	    {"Banjo (Cadeira/RP)", "PROP_HUMAN_SEAT_CHAIR_BANJO"},
	};

	// Elenco compartilhado entre Emboscadas e Gangue (indice 0 = Mix Aleatorio)
	static const RosterPedEntry g_NpcRoster[] = {
	    {"Mix Aleatorio (Todos)", "", "WEAPON_REPEATER_CARBINE"},
	    {"Povo da Noite", "G_M_M_UniNightFolk_01", "WEAPON_MELEE_MACHETE"},
	    {"Vampiro de Saint Denis", "CS_Vampire", "WEAPON_MELEE_KNIFE"},
	    {"Robo do Marko Dragic", "CS_CrackpotRobot", "WEAPON_UNARMED"},
	    {"Sonny (Doido do Pantano)", "CS_SwampFreak", "WEAPON_MELEE_HATCHET"},
	    {"Bandidos", "G_M_M_UniBanditos_01", "WEAPON_REPEATER_CARBINE"},
	    {"Irma Calderon", "CS_SisterCalderon", "WEAPON_REVOLVER_CATTLEMAN"},
	    {"William (Herbalista)", "CS_herbalist", "WEAPON_MELEE_KNIFE"},
	    {"Joe Butler", "CS_JoeButler", "WEAPON_REPEATER_CARBINE"},
	    {"Bruxa / Eremita (Mulher)", "U_F_O_Hermit_woman_01", "WEAPON_SHOTGUN_DOUBLEBARREL"},
	    {"Eremita da Escopeta", "U_M_M_Hermit_01", "WEAPON_SHOTGUN_DOUBLEBARREL"},
	    {"Hayden Russell (Soldado)", "U_M_O_CmRCivilWarCommando_01", "WEAPON_REPEATER_CARBINE"},
	    {"Gertrude Braithwaite", "U_F_Y_BRAITHWAITESSECRET_01", "WEAPON_MELEE_KNIFE"},
	    {"Charles Chatenay", "CS_CharlesChatenay", "WEAPON_REVOLVER_CATTLEMAN"},
	    {"Bray Aberdeen", "CS_AberdeenPigFarmer", "WEAPON_MELEE_HATCHET"},
	    {"Elijah Watson", "CS_Watsons_01", "WEAPON_SHOTGUN_DOUBLEBARREL"},
	    {"Arturo Bullard (Balonista)", "CS_BalloonOperator", "WEAPON_REVOLVER_CATTLEMAN"},
	    {"Benjamin Lazarus (Magico)", "CS_THEATER_BULLETCATCHER", "WEAPON_REVOLVER_CATTLEMAN"},
	    {"Ethan Watson", "CS_Watsons_02", "WEAPON_REPEATER_CARBINE"},
	    {"Iain Gray", "G_M_M_UniGrays_01", "WEAPON_REPEATER_CARBINE"},
	    {"Archer Fordham (Agente)", "CS_ARCHERFORDHAM", "WEAPON_REVOLVER_CATTLEMAN"},
	    {"Flaco Hernandez", "CS_Flaco", "WEAPON_REVOLVER_CATTLEMAN"},
	    {"Joaquin Arroyo", "U_M_M_BHT_BANDITOSHACK", "WEAPON_REPEATER_CARBINE"},
	    {"Chelonian Master", "CS_ChelonianMaster", "WEAPON_REVOLVER_CATTLEMAN"},
	    {"Anastasia", "CS_VALPROSTITUTE_01", "WEAPON_REVOLVER_CATTLEMAN"},
	    {"Oswald Dunbar (Xerife)", "U_M_M_BlWPoliceChief_01", "WEAPON_REPEATER_CARBINE"},
	    {"Cassidy (Cego)", "CS_BlindManCassidy", "WEAPON_MELEE_KNIFE"},
	    {"Bob Brownlee (Sol)", "CS_SUNWORSHIPPER", "WEAPON_MELEE_HATCHET"},
	    {"Father O'Leary (Padre)", "U_M_M_NbxPriest_01", "WEAPON_SHOTGUN_DOUBLEBARREL"},
	    {"Old Cajun", "CS_CAJUN", "WEAPON_MELEE_MACHETE"},
	};

	static const char* g_MixedWeapons[] = {
	    "WEAPON_REPEATER_CARBINE",
	    "WEAPON_REVOLVER_CATTLEMAN",
	    "WEAPON_SHOTGUN_DOUBLEBARREL",
	    "WEAPON_MELEE_MACHETE",
	    "WEAPON_MELEE_HATCHET",
	    "WEAPON_MELEE_KNIFE",
	};

	static const HorseChoiceEntry g_GangHorses[] = {
	    {"Arabe Branco", "A_C_Horse_Arabian_White"},
	    {"Arabe Preto", "A_C_Horse_Arabian_Black"},
	    {"Turcomeno Dourado", "A_C_Horse_Turkoman_Gold"},
	    {"Shire (Gigante)", "A_C_Horse_Shire_DarkBay"},
	    {"Mustang Tigrado", "A_C_Horse_Mustang_TigerStripedBay"},
	    {"Burro (Zoeira)", "A_C_Donkey_01"},
	};

	constexpr std::array<std::uint32_t, 12> g_ChestHashes = {
	    "p_cs_treasurechest01x"_J,
	    "p_treasurechest01x"_J,
	    "p_treasurechest02x"_J,
	    "p_chest_med_l"_J,
	    "p_chest_med_r"_J,
	    "p_lootablechest01x"_J,
	    "p_strongbox01x"_J,
	    "p_strongbox02x"_J,
	    "p_cashbox01x"_J,
	    "p_lockbox01x"_J,
	    "s_lootable_chest01x"_J,
	    "mp005_p_m_treasurechest01x"_J,
	};

	static std::mutex g_SpawnedMutex;
	static std::vector<SpawnedObjectEntry> g_SpawnedObjects;
	static int g_SelectedSpawnedIndex = -1;
	static std::vector<SpawnedBoatEntry> g_SpawnedBoats;
	static int g_SelectedBoatIndex = -1;
	static std::vector<SpawnedArtilleryEntry> g_SpawnedArtillery;
	static int g_SelectedArtilleryIndex = -1;
	static std::vector<::Ped> g_AmbushPeds;
	static std::vector<GangMemberEntry> g_GangMembers;

	static std::atomic<bool> g_UfoEventRunning        = false;
	static std::atomic<bool> g_UfoCancelRequested     = false;
	static std::atomic<std::uint64_t> g_AmbushWaveId  = 0;
	static std::atomic<std::uint64_t> g_GangWaveId    = 0;
	static std::atomic<bool> g_GangAutoMount          = true;
	static std::atomic<bool> g_GangCeaseFire          = false;
	static std::atomic<int> g_GangHorseIdx            = 0;

	// Estado do OVNI Pilotavel (Experimental)
	static ::Object g_PilotableUfo                  = 0;
	static std::atomic<bool> g_UfoPilotActive       = false;
	static std::atomic<std::uint64_t> g_UfoPilotSeq = 0;
	static std::atomic<float> g_UfoPilotSpeed       = 0.65f;
	static std::atomic<float> g_UfoPilotOffsetZ     = 0.0f;
	static std::atomic<bool> g_UfoPilotInvisible    = true;
	static std::atomic<bool> g_UfoPilotSpin         = true;
	static std::atomic<bool> g_UfoPilotNoCollision  = true;

	static std::string ToLowerStr(std::string str)
	{
		for (char& c : str)
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		return str;
	}

	static bool IsKeyHeld(int vk)
	{
		return (GetAsyncKeyState(vk) & 0x8000) != 0;
	}

	static int RandomInt(int minVal, int maxVal)
	{
		static std::mt19937 rng(std::random_device{}());
		std::uniform_int_distribution<int> dist(minVal, maxVal);
		return dist(rng);
	}

	static bool TryRequestControl(int handle, int maxTicks = 15)
	{
		if (!handle || !ENTITY::DOES_ENTITY_EXIST(handle))
			return false;
		if (NETWORK::NETWORK_HAS_CONTROL_OF_ENTITY(handle))
			return true;

		NETWORK::NETWORK_REQUEST_CONTROL_OF_ENTITY(handle);
		for (int i = 0; i < maxTicks; i++)
		{
			if (NETWORK::NETWORK_HAS_CONTROL_OF_ENTITY(handle))
				return true;
			ScriptMgr::Yield();
		}
		return NETWORK::NETWORK_HAS_CONTROL_OF_ENTITY(handle);
	}

	static Hash TryLoadPedModelWithFallback(const std::string& primaryModel, const std::string& fallbackModel = "G_M_M_UniBanditos_01")
	{
		const std::array<std::string, 2> candidates = {primaryModel, fallbackModel};
		for (const auto& candidate : candidates)
		{
			if (candidate.empty())
				continue;

			Hash hash = MISC::GET_HASH_KEY(candidate.c_str());
			if (!STREAMING::IS_MODEL_VALID(hash))
				continue;

			STREAMING::REQUEST_MODEL(hash, false);
			int tries = 0;
			while (!STREAMING::HAS_MODEL_LOADED(hash) && tries < 60)
			{
				ScriptMgr::Yield();
				tries++;
			}

			if (STREAMING::HAS_MODEL_LOADED(hash))
				return hash;
		}
		return 0;
	}

	static bool TryGetWaterHeight(float x, float y, float baseZ, float& outWaterZ)
	{
		const float zOffsets[] = {0.0f, -0.5f, -1.0f, -1.5f, -2.0f, -3.0f, 0.5f, 1.0f};
		for (float dz : zOffsets)
		{
			float wz = 0.0f;
			if (WATER::GET_WATER_HEIGHT(x, y, baseZ + dz, &wz) && std::abs(baseZ - wz) <= 15.0f)
			{
				outWaterZ = wz;
				return true;
			}
			if (WATER::GET_WATER_HEIGHT_NO_WAVES(x, y, baseZ + dz, &wz) && std::abs(baseZ - wz) <= 15.0f)
			{
				outWaterZ = wz;
				return true;
			}
		}
		return false;
	}

	static ::Ped FindClosestAlivePlayerPed(const rage::fvector3& fromPos, float maxDist)
	{
		::Ped bestPed  = 0;
		float bestDist = maxDist;

		for (int p = 0; p < 32; p++)
		{
			if (!NETWORK::NETWORK_IS_PLAYER_ACTIVE(p))
				continue;

			::Ped pPed = PLAYER::GET_PLAYER_PED(p);
			if (!pPed || !ENTITY::DOES_ENTITY_EXIST(pPed) || ENTITY::IS_ENTITY_DEAD(pPed))
				continue;

			YimMenu::Entity pEnt(pPed);
			if (!pEnt.IsValid())
				continue;

			float d = fromPos.GetDistance(pEnt.GetPosition());
			if (d < bestDist)
			{
				bestDist = d;
				bestPed  = pPed;
			}
		}

		if (!bestPed)
		{
			auto localPed = Self::GetPed().GetHandle();
			if (localPed && ENTITY::DOES_ENTITY_EXIST(localPed) && !ENTITY::IS_ENTITY_DEAD(localPed))
				bestPed = localPed;
		}

		return bestPed;
	}

	static void SpawnArtilleryUnit(const std::string& modelName, const std::string& displayName, float distance, bool freezeOnSpawn)
	{
		FiberPool::Push([modelName, displayName, distance, freezeOnSpawn] {
			auto pedHandle = Self::GetPed().GetHandle();
			auto coords    = Self::GetPed().GetPosition();
			auto dir       = ENTITY::GET_ENTITY_FORWARD_VECTOR(pedHandle);
			float heading  = ENTITY::GET_ENTITY_HEADING(pedHandle);

			float sx = coords.x + dir.x * distance;
			float sy = coords.y + dir.y * distance;
			float sz = coords.z;

			float groundZ = 0.0f;
			if (MISC::GET_GROUND_Z_FOR_3D_COORD(sx, sy, coords.z + 5.0f, &groundZ, false))
				sz = groundZ;

			auto art = Vehicle::Create(Joaat(modelName), {sx, sy, sz}, heading);
			if (art && art.IsValid())
			{
				art.SetRotation({0.0f, 0.0f, heading});
				art.SetFrozen(freezeOnSpawn);

				{
					std::lock_guard lock(g_SpawnedMutex);
					g_SpawnedArtillery.push_back({art, displayName.empty() ? modelName : displayName, freezeOnSpawn});
					g_SelectedArtilleryIndex = static_cast<int>(g_SpawnedArtillery.size()) - 1;
				}

				Notifications::Show("Artilharia", displayName + " spawnado!", NotificationType::Success);
			}
			else
			{
				Notifications::Show("Artilharia", "Nao foi possivel criar este modelo aqui.", NotificationType::Warning);
			}
		});
	}

	static void MoveArtilleryRelative(int index, float forwardDelta, float rightDelta, float upDelta)
	{
		FiberPool::Push([index, forwardDelta, rightDelta, upDelta] {
			YimMenu::Entity art(0);
			{
				std::lock_guard lock(g_SpawnedMutex);
				if (index < 0 || index >= static_cast<int>(g_SpawnedArtillery.size()))
					return;
				art = g_SpawnedArtillery[index].entity;
			}

			if (!art.IsValid())
				return;

			if (!art.HasControl() && !TryRequestControl(art.GetHandle()))
				return;

			auto pos      = art.GetPosition();
			float heading = art.GetRotation().z;
			float rad     = heading * 0.0174532925f;

			float fwdX   = -std::sin(rad);
			float fwdY   = std::cos(rad);
			float rightX = std::cos(rad);
			float rightY = std::sin(rad);

			pos.x += fwdX * forwardDelta + rightX * rightDelta;
			pos.y += fwdY * forwardDelta + rightY * rightDelta;
			pos.z += upDelta;

			art.SetPosition(pos);
		});
	}

	static void RotateArtillery(int index, float deltaDeg)
	{
		FiberPool::Push([index, deltaDeg] {
			YimMenu::Entity art(0);
			{
				std::lock_guard lock(g_SpawnedMutex);
				if (index < 0 || index >= static_cast<int>(g_SpawnedArtillery.size()))
					return;
				art = g_SpawnedArtillery[index].entity;
			}

			if (!art.IsValid())
				return;

			if (!art.HasControl() && !TryRequestControl(art.GetHandle()))
				return;

			auto rot = art.GetRotation();
			rot.x    = 0.0f;
			rot.y    = 0.0f;
			rot.z    = std::fmod(rot.z + deltaDeg + 360.0f, 360.0f);
			art.SetRotation(rot);
		});
	}

	static void GroundArtillery(int index)
	{
		FiberPool::Push([index] {
			YimMenu::Entity art(0);
			{
				std::lock_guard lock(g_SpawnedMutex);
				if (index < 0 || index >= static_cast<int>(g_SpawnedArtillery.size()))
					return;
				art = g_SpawnedArtillery[index].entity;
			}

			if (!art.IsValid())
				return;

			if (!art.HasControl() && !TryRequestControl(art.GetHandle()))
				return;

			auto pos      = art.GetPosition();
			float groundZ = 0.0f;
			if (MISC::GET_GROUND_Z_FOR_3D_COORD(pos.x, pos.y, pos.z + 5.0f, &groundZ, false))
			{
				pos.z = groundZ;
				art.SetPosition(pos);
			}
		});
	}

	static void SetArtilleryFrozen(int index, bool freeze)
	{
		FiberPool::Push([index, freeze] {
			YimMenu::Entity art(0);
			{
				std::lock_guard lock(g_SpawnedMutex);
				if (index < 0 || index >= static_cast<int>(g_SpawnedArtillery.size()))
					return;
				art = g_SpawnedArtillery[index].entity;
			}

			if (!art.IsValid())
				return;

			if (!art.HasControl() && !TryRequestControl(art.GetHandle()))
				return;

			art.SetFrozen(freeze);
			std::lock_guard lock(g_SpawnedMutex);
			if (index >= 0 && index < static_cast<int>(g_SpawnedArtillery.size()))
				g_SpawnedArtillery[index].frozen = freeze;
		});
	}

	static void EnterArtillerySeat(int index)
	{
		FiberPool::Push([index] {
			YimMenu::Entity art(0);
			{
				std::lock_guard lock(g_SpawnedMutex);
				if (index < 0 || index >= static_cast<int>(g_SpawnedArtillery.size()))
					return;
				art = g_SpawnedArtillery[index].entity;
			}

			if (!art.IsValid())
				return;

			TryRequestControl(art.GetHandle());
			auto pedHandle = Self::GetPed().GetHandle();
			Self::GetPed().SetFrozen(false);
			TASK::CLEAR_PED_TASKS(pedHandle, true, false);
			ScriptMgr::Yield();

			if (art.IsValid())
				PED::SET_PED_INTO_VEHICLE(pedHandle, art.GetHandle(), -1);
		});
	}

	static void DeleteArtilleryAtIndex(int index)
	{
		FiberPool::Push([index] {
			YimMenu::Entity art(0);
			{
				std::lock_guard lock(g_SpawnedMutex);
				if (index < 0 || index >= static_cast<int>(g_SpawnedArtillery.size()))
					return;
				art = g_SpawnedArtillery[index].entity;
				g_SpawnedArtillery.erase(g_SpawnedArtillery.begin() + index);

				if (g_SpawnedArtillery.empty())
					g_SelectedArtilleryIndex = -1;
				else if (g_SelectedArtilleryIndex >= static_cast<int>(g_SpawnedArtillery.size()))
					g_SelectedArtilleryIndex = static_cast<int>(g_SpawnedArtillery.size()) - 1;
			}

			if (art.IsValid())
				art.Delete();
		});
	}

	static void DeleteAllSpawnedArtillery()
	{
		FiberPool::Push([] {
			std::vector<SpawnedArtilleryEntry> toDelete;
			{
				std::lock_guard lock(g_SpawnedMutex);
				toDelete.swap(g_SpawnedArtillery);
				g_SelectedArtilleryIndex = -1;
			}

			for (auto& entry : toDelete)
			{
				if (entry.entity.IsValid())
					entry.entity.Delete();
			}
		});
	}

	static Hash TryLoadUfoModel(const std::string& primaryModel, std::string& outUsedModel)
	{
		const std::array<std::string, 2> candidates = {primaryModel, "s_ufo02x"};
		for (const auto& candidate : candidates)
		{
			Hash hash = MISC::GET_HASH_KEY(candidate.c_str());
			if (!STREAMING::IS_MODEL_VALID(hash))
				continue;

			STREAMING::REQUEST_MODEL(hash, false);
			int tries = 0;
			while (!STREAMING::HAS_MODEL_LOADED(hash) && tries < 90)
			{
				ScriptMgr::Yield();
				tries++;
			}

			if (STREAMING::HAS_MODEL_LOADED(hash))
			{
				outUsedModel = candidate;
				return hash;
			}
		}
		return 0;
	}

	static void StartUfoEvent(const std::string& modelName, float hoverHeight, float hoverSeconds)
	{
		bool expected = false;
		if (!g_UfoEventRunning.compare_exchange_strong(expected, true))
		{
			Notifications::Show("Eventos", "Ja existe um OVNI ativo no ceu!", NotificationType::Warning);
			return;
		}
		g_UfoCancelRequested = false;

		FiberPool::Push([modelName, hoverHeight, hoverSeconds] {
			std::string usedModel = modelName;
			Hash hash             = TryLoadUfoModel(modelName, usedModel);
			if (hash == 0)
			{
				g_UfoEventRunning    = false;
				g_UfoCancelRequested = false;
				Notifications::Show("Eventos", "Nao foi possivel carregar o modelo do OVNI.", NotificationType::Warning);
				return;
			}

			auto basePos  = Self::GetPed().GetPosition();
			float startZ  = basePos.z + 75.0f;
			float targetZ = basePos.z + hoverHeight;
			float curZ    = startZ;
			float yaw     = 0.0f;

			::Object ufo = OBJECT::CREATE_OBJECT(hash, basePos.x, basePos.y, startZ, true, true, false, false, false);
			STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(hash);

			if (!ufo || !ENTITY::DOES_ENTITY_EXIST(ufo))
			{
				g_UfoEventRunning    = false;
				g_UfoCancelRequested = false;
				Notifications::Show("Eventos", "Falha ao criar o OVNI na sessao.", NotificationType::Warning);
				return;
			}

			if (!NETWORK::NETWORK_GET_ENTITY_IS_NETWORKED(ufo))
				NETWORK::NETWORK_REGISTER_ENTITY_AS_NETWORKED(ufo);

			YimMenu::Entity ent(ufo);
			ent.SetFrozen(true);

			if (usedModel != modelName)
				Notifications::Show("Eventos", "s_ufo01x falhou na sessao; usando s_ufo02x.", NotificationType::Warning);
			else
				Notifications::Show("Eventos", "OVNI detectado no ceu!", NotificationType::Success);

			while (curZ > targetZ && ENTITY::DOES_ENTITY_EXIST(ufo) && !g_UfoCancelRequested.load())
			{
				curZ -= 0.45f;
				if (curZ < targetZ)
					curZ = targetZ;
				yaw = std::fmod(yaw + 2.2f, 360.0f);

				ent.SetPosition({basePos.x, basePos.y, curZ});
				ent.SetRotation({0.0f, 0.0f, yaw});
				ScriptMgr::Yield();
			}

			auto hoverStart = std::chrono::steady_clock::now();
			float phase     = 0.0f;
			while (ENTITY::DOES_ENTITY_EXIST(ufo) && !g_UfoCancelRequested.load())
			{
				float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - hoverStart).count();
				if (elapsed >= hoverSeconds)
					break;

				phase += 0.08f;
				yaw        = std::fmod(yaw + 2.8f, 360.0f);
				float bobZ = targetZ + std::sin(phase) * 0.65f;

				ent.SetPosition({basePos.x, basePos.y, bobZ});
				ent.SetRotation({0.0f, 0.0f, yaw});
				ScriptMgr::Yield();
			}

			float climbSpeed = 0.25f;
			float maxZ       = basePos.z + 150.0f;
			while (curZ < maxZ && ENTITY::DOES_ENTITY_EXIST(ufo) && !g_UfoCancelRequested.load())
			{
				climbSpeed += 0.08f;
				curZ += climbSpeed;
				yaw = std::fmod(yaw + 8.5f, 360.0f);

				ent.SetPosition({basePos.x, basePos.y, curZ});
				ent.SetRotation({0.0f, 0.0f, yaw});
				ScriptMgr::Yield();
			}

			if (ENTITY::DOES_ENTITY_EXIST(ufo))
			{
				ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ufo, true, true);
				OBJECT::DELETE_OBJECT(&ufo);
			}

			g_UfoCancelRequested = false;
			g_UfoEventRunning    = false;
		});
	}

	static void StopPilotableUfoFlight()
	{
		g_UfoPilotActive = false;
		++g_UfoPilotSeq;
	}

	static void SpawnPilotableUfo(const std::string& modelName)
	{
		StopPilotableUfoFlight();

		FiberPool::Push([modelName] {
			::Object oldUfo = 0;
			{
				std::lock_guard lock(g_SpawnedMutex);
				oldUfo         = g_PilotableUfo;
				g_PilotableUfo = 0;
			}

			if (oldUfo && ENTITY::DOES_ENTITY_EXIST(oldUfo))
			{
				TryRequestControl(oldUfo, 10);
				ENTITY::SET_ENTITY_AS_MISSION_ENTITY(oldUfo, true, true);
				OBJECT::DELETE_OBJECT(&oldUfo);
			}

			std::string usedModel = modelName;
			Hash hash             = TryLoadUfoModel(modelName, usedModel);
			if (hash == 0)
			{
				Notifications::Show("OVNI Pilotavel", "Nao foi possivel carregar o modelo do OVNI.", NotificationType::Warning);
				return;
			}

			auto pedHandle = Self::GetPed().GetHandle();
			auto coords    = Self::GetPed().GetPosition();
			auto dir       = ENTITY::GET_ENTITY_FORWARD_VECTOR(pedHandle);
			float heading  = ENTITY::GET_ENTITY_HEADING(pedHandle);

			float sx = coords.x + dir.x * 6.0f;
			float sy = coords.y + dir.y * 6.0f;
			float sz = coords.z + 3.5f;

			::Object ufo = OBJECT::CREATE_OBJECT(hash, sx, sy, sz, true, true, false, false, false);
			STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(hash);

			if (!ufo || !ENTITY::DOES_ENTITY_EXIST(ufo))
			{
				Notifications::Show("OVNI Pilotavel", "Falha ao criar o OVNI pilotavel.", NotificationType::Warning);
				return;
			}

			if (!NETWORK::NETWORK_GET_ENTITY_IS_NETWORKED(ufo))
				NETWORK::NETWORK_REGISTER_ENTITY_AS_NETWORKED(ufo);

			YimMenu::Entity ent(ufo);
			ent.SetRotation({0.0f, 0.0f, heading});
			ent.SetFrozen(true);
			ENTITY::SET_ENTITY_COLLISION(ufo, !g_UfoPilotNoCollision.load(), false);

			{
				std::lock_guard lock(g_SpawnedMutex);
				g_PilotableUfo = ufo;
			}

			if (usedModel != modelName)
				Notifications::Show("OVNI Pilotavel", "s_ufo01x falhou; OVNI pilotavel pronto com s_ufo02x!", NotificationType::Warning);
			else
				Notifications::Show("OVNI Pilotavel", "OVNI pilotavel pronto! Clique em 'Entrar no Piloto'.", NotificationType::Success);
		});
	}

	static void EnterPilotableUfo()
	{
		if (g_UfoPilotActive.load())
			return;

		std::uint64_t seq = ++g_UfoPilotSeq;
		g_UfoPilotActive  = true;

		FiberPool::Push([seq] {
			::Object ufo = 0;
			{
				std::lock_guard lock(g_SpawnedMutex);
				ufo = g_PilotableUfo;
			}

			if (!ufo || !ENTITY::DOES_ENTITY_EXIST(ufo))
			{
				{
					std::lock_guard lock(g_SpawnedMutex);
					g_PilotableUfo = 0;
				}
				g_UfoPilotActive = false;
				Notifications::Show("OVNI Pilotavel", "O OVNI nao existe mais. Spawne outro primeiro.", NotificationType::Warning);
				return;
			}

			TryRequestControl(ufo);
			auto pedHandle = Self::GetPed().GetHandle();
			if (!pedHandle || !ENTITY::DOES_ENTITY_EXIST(pedHandle) || ENTITY::IS_ENTITY_DEAD(pedHandle))
			{
				g_UfoPilotActive = false;
				return;
			}

			TASK::CLEAR_PED_TASKS(pedHandle, true, false);
			WEAPON::SET_CURRENT_PED_WEAPON(pedHandle, static_cast<Hash>(Joaat("WEAPON_UNARMED")), true, 0, false, false);
			ScriptMgr::Yield();

			YimMenu::Entity ufoEnt(ufo);
			auto startUfoPos = ufoEnt.GetPosition();
			rage::fvector3 pos{startUfoPos.x, startUfoPos.y, startUfoPos.z - g_UfoPilotOffsetZ.load()};
			rage::fvector3 vel{0.0f, 0.0f, 0.0f};

			float flightYaw = ENTITY::GET_ENTITY_HEADING(pedHandle);
			float visualYaw = ufoEnt.GetRotation().z;

			bool appliedInvisible = g_UfoPilotInvisible.load();
			bool appliedNoCol     = g_UfoPilotNoCollision.load();

			Self::GetPed().SetFrozen(true);
			ENTITY::SET_ENTITY_VISIBLE(pedHandle, !appliedInvisible);
			ENTITY::SET_ENTITY_COLLISION(ufo, !appliedNoCol, false);

			Notifications::Show("OVNI Pilotavel", "No controle! WASD/QE voam, Espaco/Ctrl sobe/desce, Shift turbo, F sai.", NotificationType::Success);

			auto enterTime = std::chrono::steady_clock::now();

			while (g_UfoPilotActive.load() && g_UfoPilotSeq.load() == seq)
			{
				pedHandle = Self::GetPed().GetHandle();
				if (!pedHandle || !ENTITY::DOES_ENTITY_EXIST(pedHandle) || ENTITY::IS_ENTITY_DEAD(pedHandle))
					break;

				if (!ENTITY::DOES_ENTITY_EXIST(ufo))
				{
					std::lock_guard lock(g_SpawnedMutex);
					g_PilotableUfo = 0;
					break;
				}

				if (!NETWORK::NETWORK_HAS_CONTROL_OF_ENTITY(ufo))
					NETWORK::NETWORK_REQUEST_CONTROL_OF_ENTITY(ufo);

				bool wantInvisible = g_UfoPilotInvisible.load();
				if (wantInvisible != appliedInvisible)
				{
					appliedInvisible = wantInvisible;
					ENTITY::SET_ENTITY_VISIBLE(pedHandle, !appliedInvisible);
				}

				bool wantNoCol = g_UfoPilotNoCollision.load();
				if (wantNoCol != appliedNoCol)
				{
					appliedNoCol = wantNoCol;
					ENTITY::SET_ENTITY_COLLISION(ufo, !appliedNoCol, false);
				}

				bool canReadKeys = !ImGui::GetIO().WantTextInput;
				float elapsed    = std::chrono::duration<float>(std::chrono::steady_clock::now() - enterTime).count();
				if (canReadKeys && elapsed > 0.6f && IsKeyHeld('F'))
					break;

				bool turbo      = canReadKeys && IsKeyHeld(VK_SHIFT);
				float baseSpeed = g_UfoPilotSpeed.load() * (turbo ? 2.5f : 1.0f);
				float turnSpeed = turbo ? 3.0f : 2.0f;

				if (canReadKeys)
				{
					if (IsKeyHeld('A'))
						flightYaw = std::fmod(flightYaw + turnSpeed + 360.0f, 360.0f);
					if (IsKeyHeld('D'))
						flightYaw = std::fmod(flightYaw - turnSpeed + 360.0f, 360.0f);
				}

				float rad    = flightYaw * 0.0174532925f;
				float fwdX   = -std::sin(rad);
				float fwdY   = std::cos(rad);
				float rightX = std::cos(rad);
				float rightY = std::sin(rad);

				rage::fvector3 targetVel{0.0f, 0.0f, 0.0f};
				if (canReadKeys)
				{
					if (IsKeyHeld('W'))
					{
						targetVel.x += fwdX * baseSpeed;
						targetVel.y += fwdY * baseSpeed;
					}
					if (IsKeyHeld('S'))
					{
						targetVel.x -= fwdX * baseSpeed;
						targetVel.y -= fwdY * baseSpeed;
					}
					if (IsKeyHeld('E'))
					{
						targetVel.x += rightX * baseSpeed * 0.8f;
						targetVel.y += rightY * baseSpeed * 0.8f;
					}
					if (IsKeyHeld('Q'))
					{
						targetVel.x -= rightX * baseSpeed * 0.8f;
						targetVel.y -= rightY * baseSpeed * 0.8f;
					}
					if (IsKeyHeld(VK_SPACE))
						targetVel.z += baseSpeed * 0.75f;
					if (IsKeyHeld(VK_CONTROL))
						targetVel.z -= baseSpeed * 0.75f;
				}

				vel.x = vel.x * 0.78f + targetVel.x * 0.22f;
				vel.y = vel.y * 0.78f + targetVel.y * 0.22f;
				vel.z = vel.z * 0.78f + targetVel.z * 0.22f;

				pos.x += vel.x;
				pos.y += vel.y;
				pos.z += vel.z;

				Self::GetPed().SetFrozen(true);
				ENTITY::SET_ENTITY_VELOCITY(pedHandle, 0.0f, 0.0f, 0.0f);
				Self::GetPed().SetPosition(pos);
				Self::GetPed().SetRotation({0.0f, 0.0f, flightYaw});

				if (g_UfoPilotSpin.load())
					visualYaw = std::fmod(visualYaw + (turbo ? 6.0f : 2.5f), 360.0f);
				else
					visualYaw = flightYaw;

				ufoEnt.SetFrozen(true);
				ufoEnt.SetPosition({pos.x, pos.y, pos.z + g_UfoPilotOffsetZ.load()});
				ufoEnt.SetRotation({0.0f, 0.0f, visualYaw});

				ScriptMgr::Yield();
			}

			g_UfoPilotActive = false;

			auto cleanupPed = Self::GetPed().GetHandle();
			if (cleanupPed && ENTITY::DOES_ENTITY_EXIST(cleanupPed))
			{
				Self::GetPed().SetFrozen(false);
				ENTITY::SET_ENTITY_VELOCITY(cleanupPed, 0.0f, 0.0f, 0.0f);
				ENTITY::SET_ENTITY_VISIBLE(cleanupPed, true);
			}

			if (ENTITY::DOES_ENTITY_EXIST(ufo))
			{
				YimMenu::Entity ent(ufo);
				if (ent.IsValid() && (ent.HasControl() || TryRequestControl(ufo, 5)))
					ent.SetFrozen(true);
			}

			Notifications::Show("OVNI Pilotavel", "Voce saiu do controle do OVNI.", NotificationType::Success);
		});
	}

	static void SummonPilotableUfoHere()
	{
		if (g_UfoPilotActive.load())
			return;

		FiberPool::Push([] {
			::Object ufo = 0;
			{
				std::lock_guard lock(g_SpawnedMutex);
				ufo = g_PilotableUfo;
			}

			if (!ufo || !ENTITY::DOES_ENTITY_EXIST(ufo))
			{
				{
					std::lock_guard lock(g_SpawnedMutex);
					g_PilotableUfo = 0;
				}
				Notifications::Show("OVNI Pilotavel", "Nenhum OVNI pilotavel na sessao.", NotificationType::Warning);
				return;
			}

			TryRequestControl(ufo);
			auto pedHandle = Self::GetPed().GetHandle();
			auto coords    = Self::GetPed().GetPosition();
			auto dir       = ENTITY::GET_ENTITY_FORWARD_VECTOR(pedHandle);

			YimMenu::Entity ent(ufo);
			ent.SetFrozen(true);
			ent.SetPosition({coords.x + dir.x * 6.0f, coords.y + dir.y * 6.0f, coords.z + 3.5f});
			Notifications::Show("OVNI Pilotavel", "OVNI trazido para perto de voce.", NotificationType::Success);
		});
	}

	static void DeletePilotableUfo()
	{
		StopPilotableUfoFlight();

		FiberPool::Push([] {
			ScriptMgr::Yield();
			ScriptMgr::Yield();

			::Object ufo = 0;
			{
				std::lock_guard lock(g_SpawnedMutex);
				ufo            = g_PilotableUfo;
				g_PilotableUfo = 0;
			}

			auto pedHandle = Self::GetPed().GetHandle();
			if (pedHandle && ENTITY::DOES_ENTITY_EXIST(pedHandle))
			{
				Self::GetPed().SetFrozen(false);
				ENTITY::SET_ENTITY_VISIBLE(pedHandle, true);
			}

			if (ufo && ENTITY::DOES_ENTITY_EXIST(ufo))
			{
				TryRequestControl(ufo, 10);
				ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ufo, true, true);
				OBJECT::DELETE_OBJECT(&ufo);
			}

			Notifications::Show("OVNI Pilotavel", "OVNI pilotavel removido.", NotificationType::Success);
		});
	}

	static void RunAmbushWatchdog(std::uint64_t waveId)
	{
		FiberPool::Push([waveId] {
			for (int w = 0; w < 20 && g_AmbushWaveId.load() == waveId; w++)
				ScriptMgr::Yield();

			auto startTime = std::chrono::steady_clock::now();
			while (g_AmbushWaveId.load() == waveId)
			{
				float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count();
				if (elapsed > 60.0f)
					break;

				std::vector<::Ped> snapshot;
				{
					std::lock_guard lock(g_SpawnedMutex);
					snapshot = g_AmbushPeds;
				}

				if (snapshot.empty())
					break;

				bool anyAlive = false;

				for (auto enemy : snapshot)
				{
					if (!enemy || !ENTITY::DOES_ENTITY_EXIST(enemy) || ENTITY::IS_ENTITY_DEAD(enemy))
						continue;
					anyAlive = true;

					if (!NETWORK::NETWORK_HAS_CONTROL_OF_ENTITY(enemy))
						continue;

					if (PED::IS_PED_IN_COMBAT(enemy, 0))
						continue;

					YimMenu::Entity enemyEnt(enemy);
					if (!enemyEnt.IsValid())
						continue;

					PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(enemy, false);
					PED::SET_PED_KEEP_TASK(enemy, true);

					::Ped target = FindClosestAlivePlayerPed(enemyEnt.GetPosition(), 100.0f);
					if (target)
						TASK::TASK_COMBAT_PED(enemy, target, 0, 16);
					else
						TASK::TASK_COMBAT_HATED_TARGETS_AROUND_PED(enemy, 120.0f, 0, 0);
				}

				if (!anyAlive)
					break;

				for (int t = 0; t < 35 && g_AmbushWaveId.load() == waveId; t++)
					ScriptMgr::Yield();
			}
		});
	}

	static void SpawnAmbushGroup(int rosterIndex, bool mixedWeapons, int count, float distance)
	{
		FiberPool::Push([rosterIndex, mixedWeapons, count, distance] {
			auto localPed   = Self::GetPed().GetHandle();
			auto coords     = Self::GetPed().GetPosition();
			float baseHead  = ENTITY::GET_ENTITY_HEADING(localPed);
			Hash enemyRel   = static_cast<Hash>(Joaat("REL_CRIMINALS"));
			Hash robotHash  = static_cast<Hash>(Joaat("CS_CrackpotRobot"));
			Hash unarmed    = static_cast<Hash>(Joaat("WEAPON_UNARMED"));
			int rosterCount = static_cast<int>(sizeof(g_NpcRoster) / sizeof(g_NpcRoster[0]));
			int mixWepCount = static_cast<int>(sizeof(g_MixedWeapons) / sizeof(g_MixedWeapons[0]));
			int spawned     = 0;

			const std::array<Hash, 10> hostileGroups = {
			    static_cast<Hash>(Joaat("PLAYER")),
			    static_cast<Hash>(Joaat("CIVMALE")),
			    static_cast<Hash>(Joaat("CIVFEMALE")),
			    static_cast<Hash>(Joaat("LAW")),
			    static_cast<Hash>(Joaat("REL_COP")),
			    static_cast<Hash>(Joaat("REL_TOWN_FOLK")),
			    static_cast<Hash>(Joaat("REL_CIVMALE")),
			    static_cast<Hash>(Joaat("REL_CIVFEMALE")),
			    static_cast<Hash>(Joaat("REL_SECURITY_GUARD")),
			    static_cast<Hash>(Joaat("REL_NO_RELATIONSHIP")),
			};

			for (Hash grp : hostileGroups)
			{
				PED::SET_RELATIONSHIP_BETWEEN_GROUPS(5, enemyRel, grp);
				PED::SET_RELATIONSHIP_BETWEEN_GROUPS(5, grp, enemyRel);
			}

			for (int i = 0; i < count; i++)
			{
				int chosenIdx     = (rosterIndex == 0) ? RandomInt(1, rosterCount - 1) : rosterIndex;
				const auto& entry = g_NpcRoster[chosenIdx];
				Hash pedHash      = TryLoadPedModelWithFallback(entry.model);
				if (pedHash == 0)
					continue;

				float spreadDeg = (count > 1) ? (-65.0f + (130.0f * i / static_cast<float>(count - 1))) : 0.0f;
				float angleRad  = (baseHead + spreadDeg) * 0.0174532925f;
				float sx        = coords.x - std::sin(angleRad) * distance;
				float sy        = coords.y + std::cos(angleRad) * distance;
				float sz        = coords.z;

				float groundZ = 0.0f;
				if (MISC::GET_GROUND_Z_FOR_3D_COORD(sx, sy, coords.z + 30.0f, &groundZ, false))
					sz = groundZ;

				::Ped enemy = PED::CREATE_PED(pedHash, sx, sy, sz, std::fmod(baseHead + 180.0f, 360.0f), true, false, false, false);
				STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(pedHash);

				if (enemy && ENTITY::DOES_ENTITY_EXIST(enemy))
				{
					if (!NETWORK::NETWORK_GET_ENTITY_IS_NETWORKED(enemy))
						NETWORK::NETWORK_REGISTER_ENTITY_AS_NETWORKED(enemy);

					PED::_SET_RANDOM_OUTFIT_VARIATION(enemy, true);
					PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(enemy, false);
					PED::SET_PED_KEEP_TASK(enemy, true);
					PED::SET_PED_RELATIONSHIP_GROUP_HASH(enemy, enemyRel);
					PED::SET_PED_COMBAT_ATTRIBUTES(enemy, 46, true);
					PED::SET_PED_COMBAT_ATTRIBUTES(enemy, 5, true);
					PED::SET_PED_FLEE_ATTRIBUTES(enemy, 0, false);

					int baseMaxHealth = ENTITY::GET_ENTITY_MAX_HEALTH(enemy, false);
					int boostedHealth = (baseMaxHealth > 0 ? baseMaxHealth : 150) * 3;
					ENTITY::SET_ENTITY_MAX_HEALTH(enemy, boostedHealth);
					ENTITY::SET_ENTITY_HEALTH(enemy, boostedHealth, 0);

					const char* wepName = mixedWeapons ? g_MixedWeapons[RandomInt(0, mixWepCount - 1)] : entry.defaultWeapon;
					Hash weapon         = MISC::GET_HASH_KEY(wepName);
					if (pedHash != robotHash && weapon != unarmed)
					{
						WEAPON::GIVE_WEAPON_TO_PED(enemy, weapon, 100, true, true, 0, false, 0.5f, 1.0f, 0, true, 0.0f, false);
						WEAPON::SET_CURRENT_PED_WEAPON(enemy, weapon, true, 0, false, false);
					}

					if (pedHash == robotHash)
					{
						::Ped target = FindClosestAlivePlayerPed({sx, sy, sz}, 100.0f);
						if (target)
							TASK::TASK_COMBAT_PED(enemy, target, 0, 16);
						else
							TASK::TASK_COMBAT_HATED_TARGETS_AROUND_PED(enemy, 120.0f, 0, 0);
					}
					else
					{
						TASK::TASK_COMBAT_HATED_TARGETS_AROUND_PED(enemy, 120.0f, 0, 0);
					}

					std::lock_guard lock(g_SpawnedMutex);
					g_AmbushPeds.push_back(enemy);
					spawned++;
				}
			}

			std::uint64_t waveId = ++g_AmbushWaveId;
			RunAmbushWatchdog(waveId);
			Notifications::Show("Emboscada", std::format("Horda hostil (3x HP) ativa para todos na area ({} inimigos).", spawned), NotificationType::Warning);
		});
	}

	static void ClearAmbushGroup()
	{
		++g_AmbushWaveId;
		FiberPool::Push([] {
			std::vector<::Ped> toDelete;
			{
				std::lock_guard lock(g_SpawnedMutex);
				toDelete.swap(g_AmbushPeds);
			}

			for (auto ped : toDelete)
			{
				if (ENTITY::DOES_ENTITY_EXIST(ped))
				{
					TryRequestControl(ped, 5);
					ENTITY::SET_ENTITY_AS_MISSION_ENTITY(ped, true, true);
					PED::DELETE_PED(&ped);
				}
			}

			Notifications::Show("Emboscada", "NPCs da emboscada removidos.", NotificationType::Success);
		});
	}

	static ::Ped SpawnHorseForGangMember(::Ped member, int horseIdx)
	{
		int horseCount = static_cast<int>(sizeof(g_GangHorses) / sizeof(g_GangHorses[0]));
		if (horseIdx < 0 || horseIdx >= horseCount)
			horseIdx = 0;

		Hash horseHash = TryLoadPedModelWithFallback(g_GangHorses[horseIdx].model, "A_C_Horse_Arabian_White");
		if (horseHash == 0)
			return 0;

		YimMenu::Entity memEnt(member);
		auto pos      = memEnt.IsValid() ? memEnt.GetPosition() : Self::GetPed().GetPosition();
		float heading = ENTITY::GET_ENTITY_HEADING(member);

		::Ped horse = PED::CREATE_PED(horseHash, pos.x + 1.5f, pos.y + 1.5f, pos.z, heading, true, false, false, false);
		STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(horseHash);

		if (horse && ENTITY::DOES_ENTITY_EXIST(horse))
		{
			if (!NETWORK::NETWORK_GET_ENTITY_IS_NETWORKED(horse))
				NETWORK::NETWORK_REGISTER_ENTITY_AS_NETWORKED(horse);

			PED::_SET_RANDOM_OUTFIT_VARIATION(horse, true);
			int maxHp = ENTITY::GET_ENTITY_MAX_HEALTH(horse, false);
			int hp    = (maxHp > 0 ? maxHp : 200) * 2;
			ENTITY::SET_ENTITY_MAX_HEALTH(horse, hp);
			ENTITY::SET_ENTITY_HEALTH(horse, hp, 0);
		}
		return horse;
	}

	static void MountAllGangMembers(bool replaceHorses)
	{
		FiberPool::Push([replaceHorses] {
			std::vector<GangMemberEntry> snapshot;
			{
				std::lock_guard lock(g_SpawnedMutex);
				snapshot = g_GangMembers;
			}

			int horseIdx = g_GangHorseIdx.load();
			for (auto& m : snapshot)
			{
				if (!m.ped || !ENTITY::DOES_ENTITY_EXIST(m.ped) || ENTITY::IS_ENTITY_DEAD(m.ped))
					continue;

				TryRequestControl(m.ped, 5);

				if (replaceHorses && m.horse && ENTITY::DOES_ENTITY_EXIST(m.horse))
				{
					TryRequestControl(m.horse, 5);
					ENTITY::SET_ENTITY_AS_MISSION_ENTITY(m.horse, true, true);
					PED::DELETE_PED(&m.horse);
					m.horse = 0;
				}

				if (!m.horse || !ENTITY::DOES_ENTITY_EXIST(m.horse) || ENTITY::IS_ENTITY_DEAD(m.horse))
					m.horse = SpawnHorseForGangMember(m.ped, horseIdx);

				if (m.horse && ENTITY::DOES_ENTITY_EXIST(m.horse))
				{
					if (!PED::IS_PED_ON_MOUNT(m.ped))
						PED::SET_PED_ONTO_MOUNT(m.ped, m.horse, -1, true);
				}
			}

			{
				std::lock_guard lock(g_SpawnedMutex);
				for (size_t i = 0; i < g_GangMembers.size() && i < snapshot.size(); i++)
				{
					if (g_GangMembers[i].ped == snapshot[i].ped)
						g_GangMembers[i].horse = snapshot[i].horse;
				}
			}
		});
	}

	static void DismountAllGangMembers()
	{
		FiberPool::Push([] {
			std::vector<GangMemberEntry> snapshot;
			{
				std::lock_guard lock(g_SpawnedMutex);
				snapshot = g_GangMembers;
			}

			for (const auto& m : snapshot)
			{
				if (!m.ped || !ENTITY::DOES_ENTITY_EXIST(m.ped) || ENTITY::IS_ENTITY_DEAD(m.ped))
					continue;

				if (PED::IS_PED_ON_MOUNT(m.ped))
				{
					TryRequestControl(m.ped, 5);
					TASK::TASK_DISMOUNT_ANIMAL(m.ped, 0, 0, 0, 0, 0);
				}
			}
		});
	}

	static void RegroupGangHere()
	{
		FiberPool::Push([] {
			std::vector<GangMemberEntry> snapshot;
			{
				std::lock_guard lock(g_SpawnedMutex);
				snapshot = g_GangMembers;
			}

			auto localPed = Self::GetPed().GetHandle();
			auto coords   = Self::GetPed().GetPosition();
			float heading = ENTITY::GET_ENTITY_HEADING(localPed);
			int groupId   = PED::GET_PED_GROUP_INDEX(localPed);
			int idx       = 0;

			for (const auto& m : snapshot)
			{
				if (!m.ped || !ENTITY::DOES_ENTITY_EXIST(m.ped) || ENTITY::IS_ENTITY_DEAD(m.ped))
					continue;

				float angleRad = (heading + 120.0f + idx * 35.0f) * 0.0174532925f;
				float tx       = coords.x - std::sin(angleRad) * 3.5f;
				float ty       = coords.y + std::cos(angleRad) * 3.5f;
				float tz       = coords.z;
				float groundZ  = 0.0f;
				if (MISC::GET_GROUND_Z_FOR_3D_COORD(tx, ty, coords.z + 10.0f, &groundZ, false))
					tz = groundZ;

				if (PED::IS_PED_ON_MOUNT(m.ped) && m.horse && ENTITY::DOES_ENTITY_EXIST(m.horse))
				{
					TryRequestControl(m.horse, 5);
					YimMenu::Entity hEnt(m.horse);
					if (hEnt.IsValid())
						hEnt.SetPosition({tx, ty, tz});
				}
				else
				{
					TryRequestControl(m.ped, 5);
					YimMenu::Entity pEnt(m.ped);
					if (pEnt.IsValid())
						pEnt.SetPosition({tx, ty, tz});
				}

				PED::SET_PED_AS_GROUP_MEMBER(m.ped, groupId);
				idx++;
			}

			Notifications::Show("Gangue", "Membros reagrupados perto de voce.", NotificationType::Success);
		});
	}

	static void RunGangWatchdog(std::uint64_t waveId)
	{
		FiberPool::Push([waveId] {
			bool lastPlayerMounted = false;
			bool initializedMount  = false;
			Hash unarmedHash       = static_cast<Hash>(Joaat("WEAPON_UNARMED"));

			while (g_GangWaveId.load() == waveId)
			{
				std::vector<GangMemberEntry> snapshot;
				{
					std::lock_guard lock(g_SpawnedMutex);
					snapshot = g_GangMembers;
				}

				if (snapshot.empty())
					break;

				auto localPed = Self::GetPed().GetHandle();
				if (localPed && ENTITY::DOES_ENTITY_EXIST(localPed) && !ENTITY::IS_ENTITY_DEAD(localPed))
				{
					bool playerMounted = PED::IS_PED_ON_MOUNT(localPed);
					if (g_GangAutoMount.load())
					{
						if (!initializedMount || playerMounted != lastPlayerMounted)
						{
							initializedMount  = true;
							lastPlayerMounted = playerMounted;
							if (playerMounted)
								MountAllGangMembers(false);
							else
								DismountAllGangMembers();
						}
					}
					else
					{
						lastPlayerMounted = playerMounted;
					}

					int groupId    = PED::GET_PED_GROUP_INDEX(localPed);
					bool ceaseFire = g_GangCeaseFire.load();
					bool anyAlive  = false;

					for (const auto& m : snapshot)
					{
						if (!m.ped || !ENTITY::DOES_ENTITY_EXIST(m.ped) || ENTITY::IS_ENTITY_DEAD(m.ped))
							continue;
						anyAlive = true;

						if (NETWORK::NETWORK_HAS_CONTROL_OF_ENTITY(m.ped))
						{
							PED::SET_PED_AS_GROUP_MEMBER(m.ped, groupId);

							if (ceaseFire)
							{
								WEAPON::SET_CURRENT_PED_WEAPON(m.ped, unarmedHash, true, 0, false, false);
								if (PED::IS_PED_IN_COMBAT(m.ped, 0))
									TASK::CLEAR_PED_TASKS(m.ped, true, false);
							}
						}
					}

					if (!anyAlive)
						break;
				}

				for (int t = 0; t < 25 && g_GangWaveId.load() == waveId; t++)
					ScriptMgr::Yield();
			}
		});
	}

	static void SpawnGangMembers(int rosterIndex, bool mixedWeapons, int count)
	{
		FiberPool::Push([rosterIndex, mixedWeapons, count] {
			int currentAlive = 0;
			{
				std::lock_guard lock(g_SpawnedMutex);
				for (const auto& m : g_GangMembers)
				{
					if (m.ped && ENTITY::DOES_ENTITY_EXIST(m.ped) && !ENTITY::IS_ENTITY_DEAD(m.ped))
						currentAlive++;
				}
			}

			int slotsLeft = 5 - currentAlive;
			if (slotsLeft <= 0)
			{
				Notifications::Show("Gangue", "Limite de 5 membros ativos atingido! Limpe a gangue primeiro.", NotificationType::Warning);
				return;
			}

			int toSpawn     = std::min(count, slotsLeft);
			auto localPed   = Self::GetPed().GetHandle();
			auto coords     = Self::GetPed().GetPosition();
			float baseHead  = ENTITY::GET_ENTITY_HEADING(localPed);
			int groupId     = PED::GET_PED_GROUP_INDEX(localPed);
			Hash playerRel  = PED::GET_PED_RELATIONSHIP_GROUP_HASH(localPed);
			Hash robotHash  = static_cast<Hash>(Joaat("CS_CrackpotRobot"));
			Hash unarmed    = static_cast<Hash>(Joaat("WEAPON_UNARMED"));
			int rosterCount = static_cast<int>(sizeof(g_NpcRoster) / sizeof(g_NpcRoster[0]));
			int mixWepCount = static_cast<int>(sizeof(g_MixedWeapons) / sizeof(g_MixedWeapons[0]));
			int spawned     = 0;

			for (int i = 0; i < toSpawn; i++)
			{
				int chosenIdx     = (rosterIndex == 0) ? RandomInt(1, rosterCount - 1) : rosterIndex;
				const auto& entry = g_NpcRoster[chosenIdx];
				Hash pedHash      = TryLoadPedModelWithFallback(entry.model);
				if (pedHash == 0)
					continue;

				float spreadDeg = (toSpawn > 1) ? (-50.0f + (100.0f * i / static_cast<float>(toSpawn - 1))) : 0.0f;
				float angleRad  = (baseHead + 180.0f + spreadDeg) * 0.0174532925f;
				float sx        = coords.x - std::sin(angleRad) * 3.5f;
				float sy        = coords.y + std::cos(angleRad) * 3.5f;
				float sz        = coords.z;

				float groundZ = 0.0f;
				if (MISC::GET_GROUND_Z_FOR_3D_COORD(sx, sy, coords.z + 15.0f, &groundZ, false))
					sz = groundZ;

				::Ped member = PED::CREATE_PED(pedHash, sx, sy, sz, baseHead, true, false, false, false);
				STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(pedHash);

				if (member && ENTITY::DOES_ENTITY_EXIST(member))
				{
					if (!NETWORK::NETWORK_GET_ENTITY_IS_NETWORKED(member))
						NETWORK::NETWORK_REGISTER_ENTITY_AS_NETWORKED(member);

					PED::_SET_RANDOM_OUTFIT_VARIATION(member, true);
					PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(member, false);
					PED::SET_PED_KEEP_TASK(member, true);
					PED::SET_PED_RELATIONSHIP_GROUP_HASH(member, playerRel);
					PED::SET_PED_AS_GROUP_MEMBER(member, groupId);
					PED::SET_PED_COMBAT_ATTRIBUTES(member, 46, true);
					PED::SET_PED_COMBAT_ATTRIBUTES(member, 5, true);
					PED::SET_PED_FLEE_ATTRIBUTES(member, 0, false);

					int baseMaxHealth = ENTITY::GET_ENTITY_MAX_HEALTH(member, false);
					int boostedHealth = (baseMaxHealth > 0 ? baseMaxHealth : 150) * 2;
					ENTITY::SET_ENTITY_MAX_HEALTH(member, boostedHealth);
					ENTITY::SET_ENTITY_HEALTH(member, boostedHealth, 0);

					const char* wepName = mixedWeapons ? g_MixedWeapons[RandomInt(0, mixWepCount - 1)] : entry.defaultWeapon;
					Hash weapon         = MISC::GET_HASH_KEY(wepName);
					if (pedHash != robotHash && weapon != unarmed)
					{
						WEAPON::GIVE_WEAPON_TO_PED(member, weapon, 200, true, true, 0, false, 0.5f, 1.0f, 0, true, 0.0f, false);
						if (!g_GangCeaseFire.load())
							WEAPON::SET_CURRENT_PED_WEAPON(member, weapon, true, 0, false, false);
					}

					::Ped horse = 0;
					if (g_GangAutoMount.load() && PED::IS_PED_ON_MOUNT(localPed))
					{
						horse = SpawnHorseForGangMember(member, g_GangHorseIdx.load());
						if (horse && ENTITY::DOES_ENTITY_EXIST(horse))
							PED::SET_PED_ONTO_MOUNT(member, horse, -1, true);
					}

					std::lock_guard lock(g_SpawnedMutex);
					g_GangMembers.push_back({member, horse, entry.label});
					spawned++;
				}
			}

			std::uint64_t waveId = ++g_GangWaveId;
			RunGangWatchdog(waveId);
			Notifications::Show("Gangue", std::format("{} membro(s) recrutado(s) (2x HP)!", spawned), NotificationType::Success);
		});
	}

	static void ClearGangMembers()
	{
		++g_GangWaveId;
		FiberPool::Push([] {
			std::vector<GangMemberEntry> toDelete;
			{
				std::lock_guard lock(g_SpawnedMutex);
				toDelete.swap(g_GangMembers);
			}

			for (auto& m : toDelete)
			{
				if (m.ped && ENTITY::DOES_ENTITY_EXIST(m.ped))
				{
					TryRequestControl(m.ped, 5);
					ENTITY::SET_ENTITY_AS_MISSION_ENTITY(m.ped, true, true);
					PED::DELETE_PED(&m.ped);
				}
				if (m.horse && ENTITY::DOES_ENTITY_EXIST(m.horse))
				{
					TryRequestControl(m.horse, 5);
					ENTITY::SET_ENTITY_AS_MISSION_ENTITY(m.horse, true, true);
					PED::DELETE_PED(&m.horse);
				}
			}

			Notifications::Show("Gangue", "Gangue e cavalos removidos.", NotificationType::Success);
		});
	}

	static void SpawnCustomObject(const std::string& modelName, const std::string& displayName, float distance, bool freezeOnSpawn)
	{
		FiberPool::Push([modelName, displayName, distance, freezeOnSpawn] {
			Hash hash = MISC::GET_HASH_KEY(modelName.c_str());
			if (!STREAMING::IS_MODEL_VALID(hash))
			{
				Notifications::Show("Spawner de Objetos", "Modelo invalido: " + modelName, NotificationType::Warning);
				return;
			}

			STREAMING::REQUEST_MODEL(hash, false);
			int tries = 0;
			while (!STREAMING::HAS_MODEL_LOADED(hash) && tries < 50)
			{
				ScriptMgr::Yield();
				tries++;
			}

			if (!STREAMING::HAS_MODEL_LOADED(hash))
			{
				Notifications::Show("Spawner de Objetos", "Nao foi possivel carregar o modelo.", NotificationType::Warning);
				return;
			}

			auto pedHandle = Self::GetPed().GetHandle();
			auto coords    = Self::GetPed().GetPosition();
			auto dir       = ENTITY::GET_ENTITY_FORWARD_VECTOR(pedHandle);
			float heading  = ENTITY::GET_ENTITY_HEADING(pedHandle);

			float spawnX = coords.x + dir.x * distance;
			float spawnY = coords.y + dir.y * distance;
			float spawnZ = coords.z;

			::Object obj = OBJECT::CREATE_OBJECT(hash, spawnX, spawnY, spawnZ, true, true, false, false, false);
			if (obj)
			{
				OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(obj, true);
				YimMenu::Entity ent(obj);
				if (ent.IsValid())
				{
					float objHeading = std::fmod(heading + 180.0f, 360.0f);
					ent.SetRotation({0.0f, 0.0f, objHeading});
					ent.SetFrozen(freezeOnSpawn);
				}

				std::lock_guard lock(g_SpawnedMutex);
				g_SpawnedObjects.push_back({obj, displayName.empty() ? modelName : displayName, freezeOnSpawn});
				g_SelectedSpawnedIndex = static_cast<int>(g_SpawnedObjects.size()) - 1;
			}

			STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(hash);
		});
	}

	static void RotateSpawnedObject(::Object handle, float deltaDeg)
	{
		FiberPool::Push([handle, deltaDeg] {
			if (!ENTITY::DOES_ENTITY_EXIST(handle))
				return;

			YimMenu::Entity ent(handle);
			if (ent.IsValid() && ent.HasControl())
			{
				auto rot = ent.GetRotation();
				rot.x    = 0.0f;
				rot.y    = 0.0f;
				rot.z    = std::fmod(rot.z + deltaDeg + 360.0f, 360.0f);
				ent.SetRotation(rot);
			}
		});
	}

	static void MoveSpawnedObjectZ(::Object handle, float deltaZ)
	{
		FiberPool::Push([handle, deltaZ] {
			if (!ENTITY::DOES_ENTITY_EXIST(handle))
				return;

			YimMenu::Entity ent(handle);
			if (ent.IsValid() && ent.HasControl())
			{
				auto pos = ent.GetPosition();
				pos.z += deltaZ;
				ent.SetPosition(pos);
			}
		});
	}

	static void GroundSpawnedObject(::Object handle)
	{
		FiberPool::Push([handle] {
			if (!ENTITY::DOES_ENTITY_EXIST(handle))
				return;

			YimMenu::Entity ent(handle);
			if (ent.IsValid() && ent.HasControl())
			{
				float yaw = ent.GetRotation().z;
				ent.SetFrozen(false);
				OBJECT::PLACE_OBJECT_ON_GROUND_PROPERLY(handle, true);
				ent.SetRotation({0.0f, 0.0f, yaw});
				ent.SetFrozen(true);

				std::lock_guard lock(g_SpawnedMutex);
				for (auto& entry : g_SpawnedObjects)
				{
					if (entry.handle == handle)
					{
						entry.frozen = true;
						break;
					}
				}
			}
		});
	}

	static void SetSpawnedObjectFrozen(::Object handle, bool freeze)
	{
		FiberPool::Push([handle, freeze] {
			if (!ENTITY::DOES_ENTITY_EXIST(handle))
				return;

			YimMenu::Entity ent(handle);
			if (ent.IsValid() && ent.HasControl())
			{
				ent.SetFrozen(freeze);
				std::lock_guard lock(g_SpawnedMutex);
				for (auto& entry : g_SpawnedObjects)
				{
					if (entry.handle == handle)
					{
						entry.frozen = freeze;
						break;
					}
				}
			}
		});
	}

	static void DeleteSpecificSpawnedObject(::Object handle)
	{
		FiberPool::Push([handle] {
			::Object obj = handle;
			if (ENTITY::DOES_ENTITY_EXIST(obj))
			{
				ENTITY::SET_ENTITY_AS_MISSION_ENTITY(obj, true, true);
				OBJECT::DELETE_OBJECT(&obj);
			}

			std::lock_guard lock(g_SpawnedMutex);
			g_SpawnedObjects.erase(
			    std::remove_if(g_SpawnedObjects.begin(), g_SpawnedObjects.end(), [handle](const SpawnedObjectEntry& e) {
				    return e.handle == handle;
			    }),
			    g_SpawnedObjects.end());

			if (g_SpawnedObjects.empty())
				g_SelectedSpawnedIndex = -1;
			else if (g_SelectedSpawnedIndex >= static_cast<int>(g_SpawnedObjects.size()))
				g_SelectedSpawnedIndex = static_cast<int>(g_SpawnedObjects.size()) - 1;
		});
	}

	static void DeleteClosestSpawnedObject()
	{
		FiberPool::Push([] {
			std::vector<SpawnedObjectEntry> snapshot;
			{
				std::lock_guard lock(g_SpawnedMutex);
				snapshot = g_SpawnedObjects;
			}

			if (snapshot.empty())
				return;

			auto myPos          = Self::GetPed().GetPosition();
			::Object closestObj = 0;
			float bestDist      = 999999.0f;

			for (const auto& entry : snapshot)
			{
				if (!ENTITY::DOES_ENTITY_EXIST(entry.handle))
					continue;

				YimMenu::Entity ent(entry.handle);
				if (!ent.IsValid())
					continue;

				float d = ent.GetPosition().GetDistance(myPos);
				if (d < bestDist)
				{
					bestDist   = d;
					closestObj = entry.handle;
				}
			}

			if (closestObj)
			{
				::Object obj = closestObj;
				ENTITY::SET_ENTITY_AS_MISSION_ENTITY(obj, true, true);
				OBJECT::DELETE_OBJECT(&obj);

				std::lock_guard lock(g_SpawnedMutex);
				g_SpawnedObjects.erase(
				    std::remove_if(g_SpawnedObjects.begin(), g_SpawnedObjects.end(), [closestObj](const SpawnedObjectEntry& e) {
					    return e.handle == closestObj;
				    }),
				    g_SpawnedObjects.end());

				if (g_SpawnedObjects.empty())
					g_SelectedSpawnedIndex = -1;
				else if (g_SelectedSpawnedIndex >= static_cast<int>(g_SpawnedObjects.size()))
					g_SelectedSpawnedIndex = static_cast<int>(g_SpawnedObjects.size()) - 1;
			}
		});
	}

	static void DeleteAllSpawnedObjects()
	{
		FiberPool::Push([] {
			std::vector<SpawnedObjectEntry> toDelete;
			{
				std::lock_guard lock(g_SpawnedMutex);
				toDelete.swap(g_SpawnedObjects);
				g_SelectedSpawnedIndex = -1;
			}

			for (auto& entry : toDelete)
			{
				::Object obj = entry.handle;
				if (ENTITY::DOES_ENTITY_EXIST(obj))
				{
					ENTITY::SET_ENTITY_AS_MISSION_ENTITY(obj, true, true);
					OBJECT::DELETE_OBJECT(&obj);
				}
			}
		});
	}

	static void DeleteChestsInSession()
	{
		FiberPool::Push([] {
			auto coords = Self::GetPed().GetPosition();
			int removed = 0;

			for (auto hash : g_ChestHashes)
			{
				for (int attempt = 0; attempt < 20; attempt++)
				{
					::Object obj = OBJECT::GET_CLOSEST_OBJECT_OF_TYPE(coords.x, coords.y, coords.z, 150.0f, hash, false, false, false);
					if (!obj || !ENTITY::DOES_ENTITY_EXIST(obj))
						break;

					if (!TryRequestControl(obj))
						break;

					ENTITY::SET_ENTITY_AS_MISSION_ENTITY(obj, true, true);
					OBJECT::DELETE_OBJECT(&obj);
					removed++;
				}
			}

			Notifications::Show(
			    "Limpeza",
			    removed > 0 ? std::format("Removidas {} caixas/baus da area.", removed) : "Nenhuma caixa/bau encontrado por perto.",
			    NotificationType::Success);
		});
	}

	static void StartScenarioOnObject(::Object handle, const std::string& scenarioName, bool invertFacing, bool useObjectPosition, float heightOffset, bool freezePed)
	{
		FiberPool::Push([handle, scenarioName, invertFacing, useObjectPosition, heightOffset, freezePed] {
			auto pedHandle = Self::GetPed().GetHandle();
			float heading  = ENTITY::GET_ENTITY_HEADING(pedHandle);

			Self::GetPed().SetFrozen(false);
			TASK::CLEAR_PED_TASKS(pedHandle, true, false);
			WEAPON::SET_CURRENT_PED_WEAPON(pedHandle, Joaat("WEAPON_UNARMED"), true, 0, false, false);
			ScriptMgr::Yield();

			if (useObjectPosition)
			{
				if (!handle || !ENTITY::DOES_ENTITY_EXIST(handle))
				{
					Notifications::Show("Interacao", "Selecione uma cadeira ou banco na lista primeiro.", NotificationType::Warning);
					return;
				}

				YimMenu::Entity ent(handle);
				if (!ent.IsValid())
					return;

				if (ent.HasControl() || TryRequestControl(handle))
					ent.SetFrozen(true);

				auto objPos = ent.GetPosition();
				auto objRot = ent.GetRotation();
				heading     = invertFacing ? std::fmod(objRot.z + 180.0f, 360.0f) : objRot.z;

				Self::GetPed().SetPosition({objPos.x, objPos.y, objPos.z + heightOffset});
				Self::GetPed().SetRotation({0.0f, 0.0f, heading});
				ScriptMgr::Yield();
			}
			else if (heightOffset != 0.0f)
			{
				auto myPos = Self::GetPed().GetPosition();
				Self::GetPed().SetPosition({myPos.x, myPos.y, myPos.z + heightOffset});
				ScriptMgr::Yield();
			}

			Hash scenarioHash = MISC::GET_HASH_KEY(scenarioName.c_str());
			TASK::TASK_START_SCENARIO_IN_PLACE_HASH(pedHandle, scenarioHash, -1, true, 0, heading, false);

			if (freezePed)
			{
				ScriptMgr::Yield();
				Self::GetPed().SetFrozen(true);
			}
		});
	}

	static void SpawnBoatOnWater(const std::string& modelName, const std::string& displayName, float preferredDist, bool requireWater, bool enterDriverSeat)
	{
		FiberPool::Push([modelName, displayName, preferredDist, requireWater, enterDriverSeat] {
			auto pedHandle = Self::GetPed().GetHandle();
			auto coords    = Self::GetPed().GetPosition();
			auto dir       = ENTITY::GET_ENTITY_FORWARD_VECTOR(pedHandle);
			float heading  = ENTITY::GET_ENTITY_HEADING(pedHandle);

			bool foundWater = false;
			rage::fvector3 spawnPos{};

			const float testDistances[] = {preferredDist, preferredDist + 3.0f, preferredDist + 6.0f, preferredDist + 10.0f, 4.0f, 2.5f, 0.0f};
			for (float dist : testDistances)
			{
				float tx     = coords.x + dir.x * dist;
				float ty     = coords.y + dir.y * dist;
				float waterZ = 0.0f;

				if (TryGetWaterHeight(tx, ty, coords.z, waterZ))
				{
					float finalDist = (dist < 2.5f) ? 3.5f : dist;
					spawnPos        = {coords.x + dir.x * finalDist, coords.y + dir.y * finalDist, waterZ + 0.15f};
					foundWater      = true;
					break;
				}
			}

			if (!foundWater)
			{
				if (requireWater)
				{
					Notifications::Show("Spawner de Barcos", "Nenhuma agua detectada a sua frente! Tente chegar mais perto ou desmarque 'Exigir Agua'.", NotificationType::Warning);
					return;
				}
				spawnPos = {coords.x + dir.x * preferredDist, coords.y + dir.y * preferredDist, coords.z + 0.25f};
			}

			auto boat = Vehicle::Create(Joaat(modelName), spawnPos, heading);
			if (boat && boat.IsValid())
			{
				{
					std::lock_guard lock(g_SpawnedMutex);
					g_SpawnedBoats.push_back({boat, displayName.empty() ? modelName : displayName, false});
					g_SelectedBoatIndex = static_cast<int>(g_SpawnedBoats.size()) - 1;
				}

				if (enterDriverSeat)
				{
					ScriptMgr::Yield();
					if (boat.IsValid())
						PED::SET_PED_INTO_VEHICLE(pedHandle, boat.GetHandle(), -1);
				}

				Notifications::Show("Spawner de Barcos", foundWater ? "Barco spawnado na agua!" : "Barco spawnado (modo forcado).", NotificationType::Success);
			}
			else
			{
				Notifications::Show("Spawner de Barcos", "Nao foi possivel criar este barco aqui.", NotificationType::Warning);
			}
		});
	}

	static void EnterSelectedBoatDriver(int index)
	{
		FiberPool::Push([index] {
			YimMenu::Entity boat(0);
			{
				std::lock_guard lock(g_SpawnedMutex);
				if (index < 0 || index >= static_cast<int>(g_SpawnedBoats.size()))
					return;
				boat = g_SpawnedBoats[index].entity;
			}

			if (!boat.IsValid())
			{
				Notifications::Show("Barcos", "O barco selecionado nao existe mais na sessao.", NotificationType::Warning);
				return;
			}

			TryRequestControl(boat.GetHandle());
			auto pedHandle = Self::GetPed().GetHandle();
			Self::GetPed().SetFrozen(false);
			TASK::CLEAR_PED_TASKS(pedHandle, true, false);
			ScriptMgr::Yield();

			if (boat.IsValid())
			{
				PED::SET_PED_INTO_VEHICLE(pedHandle, boat.GetHandle(), -1);
				Notifications::Show("Barcos", "Voce entrou no assento do piloto.", NotificationType::Success);
			}
		});
	}

	static void AnchorSelectedBoat(int index, bool anchor)
	{
		FiberPool::Push([index, anchor] {
			YimMenu::Entity boat(0);
			{
				std::lock_guard lock(g_SpawnedMutex);
				if (index < 0 || index >= static_cast<int>(g_SpawnedBoats.size()))
					return;
				boat = g_SpawnedBoats[index].entity;
			}

			if (!boat.IsValid())
				return;

			if (!boat.HasControl() && !TryRequestControl(boat.GetHandle()))
			{
				Notifications::Show("Ancoragem", "Nao foi possivel assumir controle do barco para ancorar.", NotificationType::Warning);
				return;
			}

			boat.SetFrozen(anchor);
			if (anchor)
				ENTITY::SET_ENTITY_VELOCITY(boat.GetHandle(), 0.0f, 0.0f, 0.0f);

			std::lock_guard lock(g_SpawnedMutex);
			if (index >= 0 && index < static_cast<int>(g_SpawnedBoats.size()))
				g_SpawnedBoats[index].anchored = anchor;

			Notifications::Show("Ancoragem", anchor ? "Barco ancorado como plataforma fixa." : "Barco solto para navegar.", NotificationType::Success);
		});
	}

	static void DeleteBoatAtIndex(int index)
	{
		FiberPool::Push([index] {
			YimMenu::Entity boat(0);
			{
				std::lock_guard lock(g_SpawnedMutex);
				if (index < 0 || index >= static_cast<int>(g_SpawnedBoats.size()))
					return;
				boat = g_SpawnedBoats[index].entity;
				g_SpawnedBoats.erase(g_SpawnedBoats.begin() + index);

				if (g_SpawnedBoats.empty())
					g_SelectedBoatIndex = -1;
				else if (g_SelectedBoatIndex >= static_cast<int>(g_SpawnedBoats.size()))
					g_SelectedBoatIndex = static_cast<int>(g_SpawnedBoats.size()) - 1;
			}

			if (boat.IsValid())
				boat.Delete();
		});
	}

	static void DeleteAllSpawnedBoats()
	{
		FiberPool::Push([] {
			std::vector<SpawnedBoatEntry> toDelete;
			{
				std::lock_guard lock(g_SpawnedMutex);
				toDelete.swap(g_SpawnedBoats);
				g_SelectedBoatIndex = -1;
			}

			for (auto& entry : toDelete)
			{
				if (entry.entity.IsValid())
					entry.entity.Delete();
			}
		});
	}

	static void EquipFishingRod()
	{
		FiberPool::Push([] {
			auto pedHandle = Self::GetPed().GetHandle();
			Self::GetPed().SetFrozen(false);
			TASK::CLEAR_PED_TASKS(pedHandle, true, false);
			ScriptMgr::Yield();

			Hash rodHash = Joaat("WEAPON_FISHINGROD");
			WEAPON::GIVE_WEAPON_TO_PED(pedHandle, rodHash, 1, true, true, 0, false, 0.5f, 1.0f, 0, true, 0.0f, false);
			ScriptMgr::Yield();
			WEAPON::SET_CURRENT_PED_WEAPON(pedHandle, rodHash, true, 0, false, false);
			Notifications::Show("Pesca", "Vara equipada! Use na margem ou em barco baixo perto da agua.", NotificationType::Success);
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
		auto events  = std::make_shared<Category>("Eventos");
		auto gang    = std::make_shared<Category>("Gangue");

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

		auto ufoGroup      = std::make_shared<Group>("Evento do OVNI (MP)");
		auto ufoPilotGroup = std::make_shared<Group>("OVNI Pilotavel [Experimental]");
		auto ambushGroup   = std::make_shared<Group>("Emboscada de NPCs (Horda 3x HP)");

		ufoGroup->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::PushID("ufo_event"_J);
			static int ufoModelIdx     = 0;
			static float hoverHeight   = 18.0f;
			static float hoverDuration = 6.0f;
			const char* ufoLabels[]    = {"OVNI Classico (s_ufo01x)", "OVNI Mount Shann (s_ufo02x)"};
			const char* ufoModels[]    = {"s_ufo01x", "s_ufo02x"};

			ImGui::TextDisabled("Desce do ceu girando, paira acima de voces e dispara embora.");
			if (ImGui::BeginCombo("Modelo do OVNI", ufoLabels[ufoModelIdx]))
			{
				for (int i = 0; i < 2; i++)
				{
					bool isSel = (ufoModelIdx == i);
					if (ImGui::Selectable(ufoLabels[i], isSel))
						ufoModelIdx = i;
					if (isSel)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}

			ImGui::SetNextItemWidth(160.0f);
			ImGui::SliderFloat("Altura ao Pairar", &hoverHeight, 10.0f, 40.0f, "%.0f m");
			ImGui::SetNextItemWidth(160.0f);
			ImGui::SliderFloat("Tempo Pairando", &hoverDuration, 3.0f, 15.0f, "%.0f s");

			if (g_UfoEventRunning.load())
			{
				ImGui::TextDisabled("OVNI em andamento no ceu...");
				ImGui::SameLine();
				if (ImGui::Button("Cancelar OVNI"))
					g_UfoCancelRequested = true;
			}
			else if (ImGui::Button("Invocar OVNI"))
			{
				StartUfoEvent(ufoModels[ufoModelIdx], hoverHeight, hoverDuration);
			}

			ImGui::PopID();
		}));

		ufoPilotGroup->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::PushID("ufo_pilot"_J);
			static int pilotModelIdx = 1;
			const char* ufoLabels[]  = {"OVNI Classico (s_ufo01x)", "OVNI Mount Shann (s_ufo02x)"};
			const char* ufoModels[]  = {"s_ufo01x", "s_ufo02x"};

			ImGui::TextDisabled("WASD: Frente/Re/Virar | QE: Lados | Espaco/Ctrl: Sobe/Desce | Shift: Turbo | F: Sair");

			if (ImGui::BeginCombo("Modelo Pilotavel", ufoLabels[pilotModelIdx]))
			{
				for (int i = 0; i < 2; i++)
				{
					bool isSel = (pilotModelIdx == i);
					if (ImGui::Selectable(ufoLabels[i], isSel))
						pilotModelIdx = i;
					if (isSel)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}

			float speed = g_UfoPilotSpeed.load();
			ImGui::SetNextItemWidth(160.0f);
			if (ImGui::SliderFloat("Velocidade de Voo", &speed, 0.20f, 2.50f, "%.2f"))
				g_UfoPilotSpeed = speed;

			float offsetZ = g_UfoPilotOffsetZ.load();
			ImGui::SetNextItemWidth(160.0f);
			if (ImGui::SliderFloat("Offset Z do OVNI", &offsetZ, -3.0f, 5.0f, "%.2f m"))
				g_UfoPilotOffsetZ = offsetZ;

			bool invisible = g_UfoPilotInvisible.load();
			if (ImGui::Checkbox("Ficar Invisivel ao Pilotar", &invisible))
				g_UfoPilotInvisible = invisible;

			ImGui::SameLine();
			bool spin = g_UfoPilotSpin.load();
			if (ImGui::Checkbox("Girar Disco ao Voar", &spin))
				g_UfoPilotSpin = spin;

			bool noCol = g_UfoPilotNoCollision.load();
			if (ImGui::Checkbox("Desligar Colisao do OVNI", &noCol))
				g_UfoPilotNoCollision = noCol;

			bool hasPilotUfo = false;
			{
				std::lock_guard lock(g_SpawnedMutex);
				hasPilotUfo = (g_PilotableUfo != 0);
			}
			bool isPiloting = g_UfoPilotActive.load();

			if (ImGui::Button("Spawnar OVNI Pilotavel"))
				SpawnPilotableUfo(ufoModels[pilotModelIdx]);

			if (hasPilotUfo)
			{
				ImGui::SameLine();
				if (isPiloting)
				{
					if (ImGui::Button("Sair do Piloto (OVNI)"))
						StopPilotableUfoFlight();
				}
				else
				{
					if (ImGui::Button("Entrar no Piloto (OVNI)"))
						EnterPilotableUfo();
				}

				if (!isPiloting)
				{
					if (ImGui::Button("Chamar OVNI Aqui"))
						SummonPilotableUfoHere();
					ImGui::SameLine();
				}

				if (ImGui::Button("Remover OVNI Pilotavel"))
					DeletePilotableUfo();
			}

			ImGui::PopID();
		}));

		ambushGroup->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::PushID("ambush_event"_J);
			static int selectedEnemyIdx = 0;
			static bool mixedWeapons    = true;
			static int enemyCount       = 4;
			static float spawnDist      = 20.0f;

			int trackedAmbush = 0;
			{
				std::lock_guard lock(g_SpawnedMutex);
				trackedAmbush = static_cast<int>(g_AmbushPeds.size());
			}

			ImGui::TextDisabled("Horda com 3x HP atacando voce, players e NPCs na area.");
			if (trackedAmbush > 0)
				ImGui::Text("Inimigos rastreados na sessao: %d", trackedAmbush);

			if (ImGui::BeginCombo("Tipo de Inimigo", g_NpcRoster[selectedEnemyIdx].label))
			{
				int count = static_cast<int>(sizeof(g_NpcRoster) / sizeof(g_NpcRoster[0]));
				for (int i = 0; i < count; i++)
				{
					bool isSel = (selectedEnemyIdx == i);
					if (ImGui::Selectable(g_NpcRoster[i].label, isSel))
						selectedEnemyIdx = i;
					if (isSel)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}

			ImGui::Checkbox("Armas Mistas (Tiro + Corpo a Corpo)", &mixedWeapons);
			ImGui::SetNextItemWidth(160.0f);
			ImGui::SliderInt("Quantidade", &enemyCount, 1, 10);
			ImGui::SetNextItemWidth(160.0f);
			ImGui::SliderFloat("Distancia", &spawnDist, 12.0f, 35.0f, "%.0f m");

			if (ImGui::Button("Iniciar Emboscada"))
				SpawnAmbushGroup(selectedEnemyIdx, mixedWeapons, enemyCount, spawnDist);
			ImGui::SameLine();
			if (ImGui::Button("Limpar Emboscada"))
				ClearAmbushGroup();

			ImGui::PopID();
		}));

		events->AddItem(ufoGroup);
		events->AddItem(ufoPilotGroup);
		events->AddItem(ambushGroup);

		auto gangGroup = std::make_shared<Group>("Minha Gangue (Guarda-Costas 2x HP - Max 5)");
		gangGroup->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::PushID("gang_menu"_J);
			static int selectedGangIdx = 0;
			static bool gangMixedWeps  = true;
			static int gangCount       = 1;

			int trackedGang = 0;
			{
				std::lock_guard lock(g_SpawnedMutex);
				trackedGang = static_cast<int>(g_GangMembers.size());
			}

			ImGui::TextDisabled("Te seguem, te protegem e revidam. Use '+1 Membro' para montar 1 a 1.");
			ImGui::Text("Membros ativos na gangue: %d / 5", trackedGang);

			if (ImGui::BeginCombo("Membro da Gangue", g_NpcRoster[selectedGangIdx].label))
			{
				int count = static_cast<int>(sizeof(g_NpcRoster) / sizeof(g_NpcRoster[0]));
				for (int i = 0; i < count; i++)
				{
					bool isSel = (selectedGangIdx == i);
					if (ImGui::Selectable(g_NpcRoster[i].label, isSel))
						selectedGangIdx = i;
					if (isSel)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}

			ImGui::Checkbox("Armas Mistas (Tiro + Corpo a Corpo)", &gangMixedWeps);
			ImGui::SetNextItemWidth(160.0f);
			ImGui::SliderInt("Quantidade", &gangCount, 1, 5);

			int horseIdx   = g_GangHorseIdx.load();
			int horseCount = static_cast<int>(sizeof(g_GangHorses) / sizeof(g_GangHorses[0]));
			if (ImGui::BeginCombo("Cavalo da Gangue", g_GangHorses[horseIdx].label))
			{
				for (int i = 0; i < horseCount; i++)
				{
					bool isSel = (horseIdx == i);
					if (ImGui::Selectable(g_GangHorses[i].label, isSel))
						g_GangHorseIdx = i;
					if (isSel)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}

			bool autoMount = g_GangAutoMount.load();
			if (ImGui::Checkbox("Auto-Montar / Desmontar com Voce", &autoMount))
				g_GangAutoMount = autoMount;

			bool ceaseFire = g_GangCeaseFire.load();
			if (ImGui::Checkbox("Modo Cacada (Cessar Fogo / Nao Atirar)", &ceaseFire))
				g_GangCeaseFire = ceaseFire;

			if (ImGui::Button("+1 Membro"))
				SpawnGangMembers(selectedGangIdx, gangMixedWeps, 1);
			ImGui::SameLine();
			if (ImGui::Button("Recrutar Quantidade"))
				SpawnGangMembers(selectedGangIdx, gangMixedWeps, gangCount);
			ImGui::SameLine();
			if (ImGui::Button("Limpar Gangue"))
				ClearGangMembers();

			if (trackedGang > 0)
			{
				if (ImGui::Button("Reagrupar Aqui"))
					RegroupGangHere();
				ImGui::SameLine();
				if (ImGui::Button("Montar Todos"))
					MountAllGangMembers(false);
				ImGui::SameLine();
				if (ImGui::Button("Desmontar Todos"))
					DismountAllGangMembers();
				ImGui::SameLine();
				if (ImGui::Button("Trocar Cavalos"))
					MountAllGangMembers(true);
			}

			ImGui::PopID();
		}));
		gang->AddItem(gangGroup);

		auto spawners              = std::make_shared<Category>("Spawners");
		auto objectSpawnerGroup    = std::make_shared<Group>("Spawner de Objetos");
		auto artillerySpawnerGroup = std::make_shared<Group>("Artilharia (Canhoes / Gatling)");
		auto boatSpawnerGroup      = std::make_shared<Group>("Spawner de Barcos (Agua)");
		auto pedSpawnerGroup       = std::make_shared<Group>("Spawner de NPCs");
		auto vehicleSpawnerGroup   = std::make_shared<Group>("Spawner de Veiculos");
		auto trainSpawnerGroup     = std::make_shared<Group>("Spawner de Trens");

		objectSpawnerGroup->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::PushID("objects"_J);
			static std::string searchBuffer;
			static std::string objModelBuffer = "p_campfire02x";
			static std::string objLabelBuffer = "[Fogueira] Fogueira Acesa (Media)";
			static int selectedCatalogIndex   = 0;
			static float spawnDistance        = 2.5f;
			static bool freezeOnSpawn         = true;
			static bool invertSitFacing       = false;
			static float sitHeightOffset      = 0.48f;
			static bool freezeWhileSitting    = true;
			static int selectedInstrumentIdx  = 0;
			static bool useObjForInstrument   = false;

			InputTextWithHint("##objsearch", "Pesquisar (ex: fogueira, cadeira, alvo...)", &searchBuffer).Draw();

			std::string searchLower = ToLowerStr(searchBuffer);
			if (ImGui::BeginListBox("##objcatalog", ImVec2(-1.0f, 150.0f)))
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

					bool isSelected = (selectedCatalogIndex == i);
					if (ImGui::Selectable(g_UsefulProps[i].label, isSelected))
					{
						selectedCatalogIndex = i;
						objModelBuffer       = g_UsefulProps[i].model;
						objLabelBuffer       = g_UsefulProps[i].label;
					}
					if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))
					{
						SpawnCustomObject(g_UsefulProps[i].model, g_UsefulProps[i].label, spawnDistance, freezeOnSpawn);
					}
				}
				ImGui::EndListBox();
			}

			ImGui::SetNextItemWidth(160.0f);
			ImGui::SliderFloat("Distancia", &spawnDistance, 1.0f, 8.0f, "%.1f m");
			ImGui::SameLine();
			ImGui::Checkbox("Congelar ao Spawnar", &freezeOnSpawn);

			InputTextWithHint("##objmodel", "Codigo do prop (ex: p_campfire02x)", &objModelBuffer).Draw();
			if (ImGui::Button("Spawnar na Frente") && !objModelBuffer.empty())
			{
				std::string label = (selectedCatalogIndex >= 0 && objModelBuffer == g_UsefulProps[selectedCatalogIndex].model)
				    ? objLabelBuffer
				    : objModelBuffer;
				SpawnCustomObject(objModelBuffer, label, spawnDistance, freezeOnSpawn);
			}

			ImGui::Separator();

			std::vector<SpawnedObjectEntry> spawnedSnapshot;
			int selectedIdx = -1;
			{
				std::lock_guard lock(g_SpawnedMutex);
				spawnedSnapshot = g_SpawnedObjects;
				if (g_SelectedSpawnedIndex >= static_cast<int>(spawnedSnapshot.size()))
					g_SelectedSpawnedIndex = static_cast<int>(spawnedSnapshot.size()) - 1;
				selectedIdx = g_SelectedSpawnedIndex;
			}

			ImGui::Text("Meus Objetos na Sessao (%d):", static_cast<int>(spawnedSnapshot.size()));
			if (ImGui::BeginListBox("##spawnedobjs", ImVec2(-1.0f, 95.0f)))
			{
				for (int i = 0; i < static_cast<int>(spawnedSnapshot.size()); i++)
				{
					std::string itemText = std::format("{}. {}{}##spobj_{}",
					    i + 1,
					    spawnedSnapshot[i].name,
					    spawnedSnapshot[i].frozen ? " [Fixo]" : "",
					    i);

					if (ImGui::Selectable(itemText.c_str(), selectedIdx == i))
					{
						std::lock_guard lock(g_SpawnedMutex);
						g_SelectedSpawnedIndex = i;
						selectedIdx            = i;
					}
				}
				ImGui::EndListBox();
			}

			::Object selectedHandle = (selectedIdx >= 0 && selectedIdx < static_cast<int>(spawnedSnapshot.size()))
			    ? spawnedSnapshot[selectedIdx].handle
			    : 0;
			bool selectedFrozen = (selectedIdx >= 0 && selectedIdx < static_cast<int>(spawnedSnapshot.size()))
			    ? spawnedSnapshot[selectedIdx].frozen
			    : true;

			if (selectedHandle)
			{
				if (ImGui::Button("Girar -45"))
					RotateSpawnedObject(selectedHandle, -45.0f);
				ImGui::SameLine();
				if (ImGui::Button("Girar +45"))
					RotateSpawnedObject(selectedHandle, 45.0f);
				ImGui::SameLine();
				if (ImGui::Button("Girar 180"))
					RotateSpawnedObject(selectedHandle, 180.0f);

				if (ImGui::Button("Descer"))
					MoveSpawnedObjectZ(selectedHandle, -0.15f);
				ImGui::SameLine();
				if (ImGui::Button("Subir"))
					MoveSpawnedObjectZ(selectedHandle, 0.15f);
				ImGui::SameLine();
				if (ImGui::Button("No Chao"))
					GroundSpawnedObject(selectedHandle);
				ImGui::SameLine();
				if (ImGui::Button(selectedFrozen ? "Soltar Fisica" : "Congelar"))
					SetSpawnedObjectFrozen(selectedHandle, !selectedFrozen);
			}

			if (ImGui::Button("Deletar Selecionado") && selectedHandle)
			{
				DeleteSpecificSpawnedObject(selectedHandle);
			}
			ImGui::SameLine();
			if (ImGui::Button("Deletar Mais Proximo"))
			{
				DeleteClosestSpawnedObject();
			}
			ImGui::SameLine();
			if (ImGui::Button("Limpar Todos"))
			{
				DeleteAllSpawnedObjects();
			}

			ImGui::Separator();
			ImGui::Text("Interacao (Cadeira / Instrumentos / Acoes):");
			ImGui::Checkbox("Inverter Lado (180)", &invertSitFacing);
			ImGui::SameLine();
			ImGui::Checkbox("Travar Altura (Evita Afundar)", &freezeWhileSitting);
			ImGui::SetNextItemWidth(160.0f);
			ImGui::SliderFloat("Altura ao Sentar", &sitHeightOffset, -0.30f, 1.00f, "%.2f m");

			if (ImGui::Button("Sentar no Objeto"))
			{
				StartScenarioOnObject(selectedHandle, "PROP_HUMAN_SEAT_CHAIR", invertSitFacing, true, sitHeightOffset, freezeWhileSitting);
			}
			ImGui::SameLine();
			if (ImGui::Button("Sentar no Chao"))
			{
				StartScenarioOnObject(0, "WORLD_HUMAN_SIT_GROUND", false, false, 0.0f, false);
			}
			ImGui::SameLine();
			if (ImGui::Button("Levantar / Destravar"))
			{
				FiberPool::Push([] {
					auto pedHandle = Self::GetPed().GetHandle();
					Self::GetPed().SetFrozen(false);
					TASK::CLEAR_PED_TASKS(pedHandle, true, false);
					WEAPON::SET_CURRENT_PED_WEAPON(pedHandle, Joaat("WEAPON_UNARMED"), true, 0, false, false);
				});
			}

			ImGui::TextDisabled("Instrumentos (audio local; nao congela o personagem):");
			if (ImGui::BeginCombo("Instrumento", g_InstrumentScenarios[selectedInstrumentIdx].label))
			{
				int instCount = static_cast<int>(sizeof(g_InstrumentScenarios) / sizeof(g_InstrumentScenarios[0]));
				for (int i = 0; i < instCount; i++)
				{
					bool isSel = (selectedInstrumentIdx == i);
					if (ImGui::Selectable(g_InstrumentScenarios[i].label, isSel))
						selectedInstrumentIdx = i;
					if (isSel)
						ImGui::SetItemDefaultFocus();
				}
				ImGui::EndCombo();
			}
			ImGui::Checkbox("Usar Objeto Selecionado no Instrumento", &useObjForInstrument);
			ImGui::SameLine();
			if (ImGui::Button("Tocar Instrumento"))
			{
				const auto& inst = g_InstrumentScenarios[selectedInstrumentIdx];
				bool useObj      = (useObjForInstrument && selectedHandle != 0);
				StartScenarioOnObject(selectedHandle, inst.scenario, invertSitFacing, useObj, useObj ? sitHeightOffset : 0.0f, false);
			}

			if (ImGui::Button("Fumar (Em Pe)"))
			{
				StartScenarioOnObject(0, "WORLD_HUMAN_SMOKE", false, false, 0.0f, false);
			}
			ImGui::SameLine();
			if (ImGui::Button("Charuto (Em Pe)"))
			{
				StartScenarioOnObject(0, "WORLD_HUMAN_SMOKE_CIGAR", false, false, 0.0f, false);
			}
			ImGui::SameLine();
			if (ImGui::Button("Beber (Em Pe)"))
			{
				StartScenarioOnObject(0, "WORLD_HUMAN_DRINKING", false, false, 0.0f, false);
			}

			if (ImGui::Button("Fumar Sentado"))
			{
				StartScenarioOnObject(selectedHandle, "PROP_HUMAN_SEAT_CHAIR_SMOKE_ROLL", invertSitFacing, true, sitHeightOffset, freezeWhileSitting);
			}
			ImGui::SameLine();
			if (ImGui::Button("Beber Sentado"))
			{
				StartScenarioOnObject(selectedHandle, "PROP_HUMAN_SEAT_CHAIR_DRINKING", invertSitFacing, true, sitHeightOffset, freezeWhileSitting);
			}

			ImGui::PopID();
		}));

		artillerySpawnerGroup->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::PushID("artillery"_J);
			static int selectedArtCatalog = 0;
			static float artDistance      = 3.5f;
			static bool freezeArtOnSpawn  = true;

			if (ImGui::BeginListBox("##artlist", ImVec2(-1.0f, 115.0f)))
			{
				int count = static_cast<int>(sizeof(g_UsefulArtillery) / sizeof(g_UsefulArtillery[0]));
				for (int i = 0; i < count; i++)
				{
					bool isSelected = (selectedArtCatalog == i);
					if (ImGui::Selectable(g_UsefulArtillery[i].label, isSelected))
						selectedArtCatalog = i;
					if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))
						SpawnArtilleryUnit(g_UsefulArtillery[i].model, g_UsefulArtillery[i].label, artDistance, freezeArtOnSpawn);
				}
				ImGui::EndListBox();
			}

			ImGui::SetNextItemWidth(160.0f);
			ImGui::SliderFloat("Distancia", &artDistance, 2.0f, 10.0f, "%.1f m");
			ImGui::SameLine();
			ImGui::Checkbox("Congelar ao Spawnar", &freezeArtOnSpawn);

			if (ImGui::Button("Spawnar Artilharia"))
			{
				SpawnArtilleryUnit(
				    g_UsefulArtillery[selectedArtCatalog].model,
				    g_UsefulArtillery[selectedArtCatalog].label,
				    artDistance,
				    freezeArtOnSpawn);
			}

			ImGui::Separator();

			std::vector<SpawnedArtilleryEntry> artSnapshot;
			int selectedArtIdx = -1;
			{
				std::lock_guard lock(g_SpawnedMutex);
				artSnapshot = g_SpawnedArtillery;
				if (g_SelectedArtilleryIndex >= static_cast<int>(artSnapshot.size()))
					g_SelectedArtilleryIndex = static_cast<int>(artSnapshot.size()) - 1;
				selectedArtIdx = g_SelectedArtilleryIndex;
			}

			ImGui::Text("Minha Artilharia na Sessao (%d):", static_cast<int>(artSnapshot.size()));
			if (ImGui::BeginListBox("##spawnedart", ImVec2(-1.0f, 90.0f)))
			{
				for (int i = 0; i < static_cast<int>(artSnapshot.size()); i++)
				{
					std::string label = std::format("{}. {}{}##spart_{}",
					    i + 1,
					    artSnapshot[i].name,
					    artSnapshot[i].frozen ? " [Fixo]" : "",
					    i);

					if (ImGui::Selectable(label.c_str(), selectedArtIdx == i))
					{
						std::lock_guard lock(g_SpawnedMutex);
						g_SelectedArtilleryIndex = i;
						selectedArtIdx           = i;
					}
				}
				ImGui::EndListBox();
			}

			bool hasArt    = (selectedArtIdx >= 0 && selectedArtIdx < static_cast<int>(artSnapshot.size()));
			bool artFrozen = hasArt ? artSnapshot[selectedArtIdx].frozen : true;

			if (hasArt)
			{
				if (ImGui::Button("Frente"))
					MoveArtilleryRelative(selectedArtIdx, 0.5f, 0.0f, 0.0f);
				ImGui::SameLine();
				if (ImGui::Button("Tras"))
					MoveArtilleryRelative(selectedArtIdx, -0.5f, 0.0f, 0.0f);
				ImGui::SameLine();
				if (ImGui::Button("Esquerda"))
					MoveArtilleryRelative(selectedArtIdx, 0.0f, -0.5f, 0.0f);
				ImGui::SameLine();
				if (ImGui::Button("Direita"))
					MoveArtilleryRelative(selectedArtIdx, 0.0f, 0.5f, 0.0f);

				if (ImGui::Button("Girar -15"))
					RotateArtillery(selectedArtIdx, -15.0f);
				ImGui::SameLine();
				if (ImGui::Button("Girar +15"))
					RotateArtillery(selectedArtIdx, 15.0f);
				ImGui::SameLine();
				if (ImGui::Button("Girar 180"))
					RotateArtillery(selectedArtIdx, 180.0f);

				if (ImGui::Button("Descer"))
					MoveArtilleryRelative(selectedArtIdx, 0.0f, 0.0f, -0.15f);
				ImGui::SameLine();
				if (ImGui::Button("Subir"))
					MoveArtilleryRelative(selectedArtIdx, 0.0f, 0.0f, 0.15f);
				ImGui::SameLine();
				if (ImGui::Button("No Chao"))
					GroundArtillery(selectedArtIdx);
				ImGui::SameLine();
				if (ImGui::Button(artFrozen ? "Soltar Fisica" : "Congelar"))
					SetArtilleryFrozen(selectedArtIdx, !artFrozen);

				if (ImGui::Button("Usar / Montar"))
					EnterArtillerySeat(selectedArtIdx);
				ImGui::SameLine();
				if (ImGui::Button("Remover Selecionado"))
					DeleteArtilleryAtIndex(selectedArtIdx);
				ImGui::SameLine();
			}

			if (ImGui::Button("Limpar Artilharia"))
			{
				DeleteAllSpawnedArtillery();
			}

			ImGui::PopID();
		}));

		boatSpawnerGroup->AddItem(std::make_shared<ImGuiItem>([] {
			ImGui::PushID("boats"_J);
			static int selectedBoatIndex   = 0;
			static float boatDistance      = 6.0f;
			static bool requireWater       = false;
			static bool enterDriverOnSpawn = false;

			ImGui::TextDisabled("Dica: deixe 'Exigir Agua' desligado em margens/costas e ancore o barco para pescar.");
			if (ImGui::BeginListBox("##boatlist", ImVec2(-1.0f, 120.0f)))
			{
				int count = static_cast<int>(sizeof(g_UsefulBoats) / sizeof(g_UsefulBoats[0]));
				for (int i = 0; i < count; i++)
				{
					bool isSelected = (selectedBoatIndex == i);
					if (ImGui::Selectable(g_UsefulBoats[i].label, isSelected))
					{
						selectedBoatIndex = i;
					}
					if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0))
					{
						SpawnBoatOnWater(g_UsefulBoats[i].model, g_UsefulBoats[i].label, boatDistance, requireWater, enterDriverOnSpawn);
					}
				}
				ImGui::EndListBox();
			}

			ImGui::SetNextItemWidth(160.0f);
			ImGui::SliderFloat("Distancia na Agua", &boatDistance, 3.0f, 15.0f, "%.0f m");
			ImGui::SameLine();
			ImGui::Checkbox("Exigir Agua", &requireWater);
			ImGui::SameLine();
			ImGui::Checkbox("Entrar (-1)", &enterDriverOnSpawn);

			if (ImGui::Button("Spawnar Barco"))
			{
				SpawnBoatOnWater(g_UsefulBoats[selectedBoatIndex].model, g_UsefulBoats[selectedBoatIndex].label, boatDistance, requireWater, enterDriverOnSpawn);
			}
			ImGui::SameLine();
			if (ImGui::Button("Bote de Apoio (Remo)"))
			{
				SpawnBoatOnWater("rowboat", "Barco a Remo (Bote Apoio)", 3.5f, false, false);
			}
			ImGui::SameLine();
			if (ImGui::Button("Equipar Vara"))
			{
				EquipFishingRod();
			}

			ImGui::Separator();

			std::vector<SpawnedBoatEntry> boatsSnapshot;
			int selectedBoatIdx = -1;
			{
				std::lock_guard lock(g_SpawnedMutex);
				boatsSnapshot = g_SpawnedBoats;
				if (g_SelectedBoatIndex >= static_cast<int>(boatsSnapshot.size()))
					g_SelectedBoatIndex = static_cast<int>(boatsSnapshot.size()) - 1;
				selectedBoatIdx = g_SelectedBoatIndex;
			}

			ImGui::Text("Meus Barcos na Sessao (%d):", static_cast<int>(boatsSnapshot.size()));
			if (ImGui::BeginListBox("##spawnedboats", ImVec2(-1.0f, 90.0f)))
			{
				for (int i = 0; i < static_cast<int>(boatsSnapshot.size()); i++)
				{
					std::string label = std::format("{}. {}{}##spboat_{}",
					    i + 1,
					    boatsSnapshot[i].name,
					    boatsSnapshot[i].anchored ? " [Ancorado]" : "",
					    i);

					if (ImGui::Selectable(label.c_str(), selectedBoatIdx == i))
					{
						std::lock_guard lock(g_SpawnedMutex);
						g_SelectedBoatIndex = i;
						selectedBoatIdx     = i;
					}
				}
				ImGui::EndListBox();
			}

			bool hasBoat      = (selectedBoatIdx >= 0 && selectedBoatIdx < static_cast<int>(boatsSnapshot.size()));
			bool boatAnchored = hasBoat ? boatsSnapshot[selectedBoatIdx].anchored : false;

			if (hasBoat)
			{
				if (ImGui::Button("Entrar no Piloto"))
					EnterSelectedBoatDriver(selectedBoatIdx);
				ImGui::SameLine();
				if (ImGui::Button(boatAnchored ? "Soltar Ancora" : "Ancorar Barco"))
					AnchorSelectedBoat(selectedBoatIdx, !boatAnchored);
				ImGui::SameLine();
				if (ImGui::Button("Remover Selecionado"))
					DeleteBoatAtIndex(selectedBoatIdx);
				ImGui::SameLine();
			}
			if (ImGui::Button("Limpar Barcos"))
			{
				DeleteAllSpawnedBoats();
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
		spawners->AddItem(artillerySpawnerGroup);
		spawners->AddItem(boatSpawnerGroup);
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
		deleteOpts->AddItem(std::make_shared<ImGuiItem>([] {
			if (ImGui::Button("Deletar Caixas/Baus"))
				DeleteChestsInSession();
		}));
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
		AddCategory(std::move(events));
		AddCategory(std::move(gang));
		AddCategory(std::move(shows));
		AddCategory(std::move(time));
	}
}
