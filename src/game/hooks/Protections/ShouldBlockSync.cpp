#include "core/commands/BoolCommand.hpp"
#include "core/frontend/Notifications.hpp"
#include "core/misc/RateLimiter.hpp"
#include "game/backend/FiberPool.hpp"
#include "game/backend/PlayerData.hpp"
#include "game/backend/Players.hpp"
#include "game/backend/Protections.hpp"
#include "game/backend/Self.hpp"
#include "game/hooks/Hooks.hpp"
#include "game/pointers/Pointers.hpp"
#include "game/rdr/Enums.hpp"
#include "game/rdr/Natives.hpp"
#include "game/rdr/Network.hpp"
#include "game/rdr/Nodes.hpp"
#include "game/rdr/data/PedModels.hpp"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <network/CNetGamePlayer.hpp>
#include <network/CNetworkScSession.hpp>
#include <network/netObject.hpp>
#include <network/rlGamerInfo.hpp>
#include <network/sync/CProjectBaseSyncDataNode.hpp>
#include <network/sync/animal/CAnimalCreationData.hpp>
#include <network/sync/animscene/CAnimSceneCreationData.hpp>
#include <network/sync/animscene/CAnimSceneInfrequentData.hpp>
#include <network/sync/object/CObjectCreationData.hpp>
#include <network/sync/ped/CPedAttachData.hpp>
#include <network/sync/ped/CPedCreationData.hpp>
#include <network/sync/ped/CPedTaskTreeData.hpp>
#include <network/sync/physical/CPhysicalAttachData.hpp>
#include <network/sync/pickup/CPickupCreationData.hpp>
#include <network/sync/player/CPlayerAppearanceData.hpp>
#include <network/sync/player/CPlayerCreationData.hpp>
#include <network/sync/player/CPlayerGameStateUncommonData.hpp>
#include <network/sync/projectile/CProjectileCreationData.hpp>
#include <network/sync/propset/CPropSetCreationData.hpp>
#include <network/sync/vehicle/CVehicleCreationData.hpp>
#include <network/sync/vehicle/CVehicleGadgetData.hpp>
#include <network/sync/vehicle/CVehicleProximityMigrationData.hpp>
#include <ped/CPed.hpp>
#include <rage/vector.hpp>
#include <train/CTrainConfig.hpp>
#include <unordered_map>
#include <unordered_set>

#define BLOCK_CRASHES 1

namespace YimMenu::Features
{
	BoolCommand _LogClones("logclones", "Log Incoming Clones", "Log clone creates and clone syncs");
	BoolCommand _AllowRemoteTPs("allowremotetp", "Allow Remote Teleports", "Allow trusted players to remote teleport you!");

	BoolCommand _AutoQuarantine("autoquarantine", "Auto Quarantine Attackers", "Automatically drops all clones and events from detected attackers for 10 minutes", true);
	BoolCommand _AutoGhostAttackers("autoghostattackers", "Auto Ghost Attackers", "Automatically hides your character from quarantined attackers", true);
	BoolCommand _BlockSpectate("blockspectate", "Block Spectate", "Attempts to prevent modders from spectating you", true);
	BoolCommand _BlockSpectateSession("blockspectatesession", "Block Spectate for Session", "Attempts to prevent modders from spectating anyone", false);
	BoolCommand _BlockAttachments("blockattach", "Block Attachments", "Prevents modders from attaching objects and peds to you, your horse or vehicle", true);
	BoolCommand _BlockVehicleFlooding("blockvehflood", "Block Vehicle Flooding", "Prevents modders from creating too many vehicles", true);
	BoolCommand _BlockEntityFlooding("blockentityflood", "Block Entity Flooding", "Prevents modders from flooding objects, peds and animals", true);

	BoolCommand _BlockGhostPeds("blockghostpeds", "Block Ghost Peds", "Blocks creation of ghost peds that are seemingly created due to a game bug", true);
}

static std::mutex g_QuarantineMutex;
static std::unordered_map<std::uint64_t, std::chrono::steady_clock::time_point> g_QuarantinedRids;

struct SyncFloodTracker
{
	std::chrono::steady_clock::time_point windowStart{};
	int count = 0;

	bool Exceeded(int maxCount, int windowSeconds)
	{
		auto now = std::chrono::steady_clock::now();
		if (count == 0 || std::chrono::duration_cast<std::chrono::seconds>(now - windowStart).count() >= windowSeconds)
		{
			windowStart = now;
			count       = 1;
			return false;
		}
		count++;
		return count > maxCount;
	}
};

static SyncFloodTracker g_ObjectFlood[32]{};
static SyncFloodTracker g_PedFlood[32]{};
static SyncFloodTracker g_AnimalFlood[32]{};
static SyncFloodTracker g_VehicleFlood[32]{};
static std::chrono::steady_clock::time_point g_LastSyncNotify[32]{};

namespace YimMenu::Hooks::Protections
{
	void QuarantinePlayerByRid(std::uint64_t rid, const char* playerName, const char* reason)
	{
		if (rid == 0 || !YimMenu::Features::_AutoQuarantine.GetState())
			return;

		auto now          = std::chrono::steady_clock::now();
		bool newlyBlocked = false;
		{
			std::lock_guard lock(g_QuarantineMutex);
			auto it = g_QuarantinedRids.find(rid);
			if (it == g_QuarantinedRids.end() || it->second <= now)
			{
				newlyBlocked = true;
			}
			g_QuarantinedRids[rid] = now + std::chrono::minutes(10);
		}

		if (newlyBlocked)
		{
			const char* name = playerName ? playerName : "Desconhecido";
			const char* why  = reason ? reason : "ataque detectado";
			LOGF(WARNING, "Auto-quarantined attacker {} (RID: {}) due to {}", name, rid, why);
			Notifications::Show("Protecoes", std::format("Atacante {} em quarentena ({})", name, why), NotificationType::Warning);

			if (YimMenu::Features::_AutoGhostAttackers.GetState())
			{
				FiberPool::Push([rid] {
					if (!Self::GetPed())
						return;

					for (auto& [_, plyr] : Players::GetPlayers())
					{
						if (plyr.IsValid() && plyr != Self::GetPlayer() && !plyr.IsFriend()
						    && static_cast<std::uint64_t>(plyr.GetRID()) == rid)
						{
							plyr.GetData().m_GhostMode = true;
							Network::ForceRemoveNetworkEntity(Self::GetPed().GetNetworkObjectId(), -1, false, plyr);
							break;
						}
					}
				});
			}
		}
	}

	bool IsRidQuarantined(std::uint64_t rid)
	{
		if (rid == 0 || !YimMenu::Features::_AutoQuarantine.GetState())
			return false;

		auto now = std::chrono::steady_clock::now();
		std::lock_guard lock(g_QuarantineMutex);
		auto it = g_QuarantinedRids.find(rid);
		if (it == g_QuarantinedRids.end())
			return false;

		if (it->second <= now)
		{
			g_QuarantinedRids.erase(it);
			return false;
		}

		return true;
	}

	static const std::unordered_set<uint32_t> g_CrashObjects = {0xD1641E60, 0x6927D266};
	static const std::unordered_set<uint32_t> g_FishModels   = {
	    "A_C_Crawfish_01"_J,
	    "A_C_FishBluegil_01_ms"_J,
	    "A_C_FishBluegil_01_sm"_J,
	    "A_C_FishBullHeadCat_01_ms"_J,
	    "A_C_FishBullHeadCat_01_sm"_J,
	    "A_C_FishChainPickerel_01_ms"_J,
	    "A_C_FishChainPickerel_01_sm"_J,
	    "A_C_FishChannelCatfish_01_lg"_J,
	    "A_C_FishChannelCatfish_01_XL"_J,
	    "A_C_FishLakeSturgeon_01_lg"_J,
	    "A_C_FishLargeMouthBass_01_lg"_J,
	    "A_C_FishLargeMouthBass_01_ms"_J,
	    "A_C_FishLongNoseGar_01_lg"_J,
	    "A_C_FishMuskie_01_lg"_J,
	    "A_C_FishNorthernPike_01_lg"_J,
	    "A_C_FishPerch_01_ms"_J,
	    "A_C_FishPerch_01_sm"_J,
	    "A_C_FishRainbowTrout_01_lg"_J,
	    "A_C_FishRainbowTrout_01_ms"_J,
	    "A_C_FishRedfinPickerel_01_ms"_J,
	    "A_C_FishRedfinPickerel_01_sm"_J,
	    "A_C_FishRockBass_01_ms"_J,
	    "A_C_FishRockBass_01_sm"_J,
	    "A_C_FishSalmonSockeye_01_lg"_J,
	    "A_C_FishSalmonSockeye_01_ml"_J,
	    "A_C_FishSalmonSockeye_01_ms"_J,
	    "A_C_FishSmallMouthBass_01_lg"_J,
	    "A_C_FishSmallMouthBass_01_ms"_J,
	};

	static const std::unordered_set<uint32_t> g_BirdModels = {
	    "a_c_prairiechicken_01"_J,
	    "a_c_cormorant_01"_J,
	    "a_c_crow_01"_J,
	    "a_c_duck_01"_J,
	    "a_c_eagle_01"_J,
	    "a_c_goosecanada_01"_J,
	    "a_c_hawk_01"_J,
	    "a_c_owl_01"_J,
	    "a_c_pelican_01"_J,
	    "a_c_pigeon"_J,
	    "a_c_raven_01"_J,
	    "a_c_cardinal_01"_J,
	    "a_c_seagull_01"_J,
	    "a_c_songbird_01"_J,
	    "a_c_turkeywild_01"_J,
	    "a_c_turkey_01"_J,
	    "a_c_turkey_02"_J,
	    "a_c_vulture_01"_J,
	    "a_c_bluejay_01"_J,
	    "a_c_cedarwaxwing_01"_J,
	    "a_c_rooster_01"_J,
	    "mp_a_c_chicken_01"_J,
	    "a_c_chicken_01"_J,
	    "a_c_californiacondor_01"_J,
	    "a_c_cranewhooping_01"_J,
	    "a_c_egret_01"_J,
	    "a_c_heron_01"_J,
	    "a_c_loon_01"_J,
	    "a_c_oriole_01"_J,
	    "a_c_carolinaparakeet_01"_J,
	    "a_c_parrot_01"_J,
	    "a_c_pheasant_01"_J,
	    "a_c_quail_01"_J,
	    "a_c_redfootedbooby_01"_J,
	    "a_c_robin_01"_J,
	    "a_c_roseatespoonbill_01"_J,
	    "a_c_sparrow_01"_J,
	    "a_c_woodpecker_01"_J,
	    "a_c_woodpecker_02"_J,
	};

	static const std::unordered_set<uint32_t> g_CageModels        = {0x99C0CFCF, 0xF3D580D3, 0xEE8254F6, 0xC2D200FE};
	static const std::unordered_set<uint32_t> g_ValidPlayerModels = {"mp_male"_J, "mp_female"_J};

	static const std::unordered_set<uint32_t> g_BlacklistedAnimScenes = {
	    "script@beat@town@peepingtom@spankscene"_J,
	    "script@story@sal1@ig@sal1_18_lenny_on_lenny@sal1_18_lenny_on_lenny"_J,
	    "script@vignette@dutch_33@player_karen@dance"_J,
	    "script@vignette@beecher@abigail_6@action_enter"_J,
	};

	static inline const char* GetSyncingPlayerName()
	{
		auto player = YimMenu::Protections::GetSyncingPlayer();
		if (player && player.GetName())
			return player.GetName();
		return "Desconhecido";
	}

	static inline void AddSyncingDetection(Detection det)
	{
		if (auto player = YimMenu::Protections::GetSyncingPlayer())
			player.AddDetection(det);
	}

	static inline void QuarantinePlayerSafe(YimMenu::Player player, const char* reason)
	{
		if (!player || !player.IsValid() || player == Self::GetPlayer() || player.IsFriend())
			return;

		QuarantinePlayerByRid(static_cast<std::uint64_t>(player.GetRID()), player.GetName(), reason);
	}

	static inline bool IsLocalProtectedObject(std::uint16_t netId)
	{
		if (auto local = Pointers.GetLocalPed(); local && local->m_NetObject && local->m_NetObject->m_ObjectId == netId)
			return true;
		if (Self::GetMount() && Self::GetMount().GetNetworkObjectId() == netId)
			return true;
		if (Self::GetVehicle() && Self::GetVehicle().GetNetworkObjectId() == netId)
			return true;
		return false;
	}

	static inline bool IsValidPlayerModel(rage::joaat_t model)
	{
		return g_ValidPlayerModels.contains(model);
	}

	static inline void CheckPlayerModel(YimMenu::Player player, uint32_t model)
	{
		if (!player)
			return;

		if (!IsValidPlayerModel(model))
			player.AddDetection(Detection::INVALID_PLAYER_MODEL);
	}

	static inline YimMenu::Player GetObjectCreator(rage::netObject* object)
	{
		if (!object || !Pointers.ScSession || !*Pointers.ScSession || !(*Pointers.ScSession)->m_SessionMultiplayer)
			return nullptr;

		for (auto& [idx, player] : Players::GetPlayers())
		{
			auto netPlayer = (*Pointers.ScSession)->m_SessionMultiplayer->GetPlayerByIndex(idx);
			if (netPlayer && netPlayer->m_SessionPeer && netPlayer->m_SessionPeer->m_Identifier.m_AccountId == object->m_Guid.GetAccountId())
			{
				return player;
			}
		}

		return nullptr;
	}

	static inline void SyncBlocked(std::string crash, YimMenu::Player source = YimMenu::Protections::GetSyncingPlayer())
	{
		if (!source)
			return;

		int id   = source.GetId();
		auto now = std::chrono::steady_clock::now();
		if (id >= 0 && id < 32)
		{
			if (std::chrono::duration_cast<std::chrono::seconds>(now - g_LastSyncNotify[id]).count() < 20)
				return;
			g_LastSyncNotify[id] = now;
		}

		auto name = source.GetName() ? source.GetName() : "Desconhecido";
		LOGF(WARNING, "Blocked {} from {}", crash, name);
		Notifications::Show("Protecoes", std::format("Bloqueado {} de {}", crash, name), NotificationType::Warning);
	}

	static inline void DeleteSyncObject(std::uint16_t object)
	{
		if (object == static_cast<std::uint16_t>(-1))
			return;

		Network::ForceRemoveNetworkEntity(object, -1, false);
	}

	static inline void DeleteSyncObjectLater(std::uint16_t object)
	{
		FiberPool::Push([object] {
			if (object == static_cast<std::uint16_t>(-1))
				return;

			Network::ForceRemoveNetworkEntity(object, -1, true);
		});
	}

	static bool ShouldBlockNode(CProjectBaseSyncDataNode* node, SyncNodeId id, NetObjType type, rage::netObject* object)
	{
		auto syncingPlayer = YimMenu::Protections::GetSyncingPlayer();

		switch (id)
		{
		case "CPedCreationNode"_J:
		{
			auto& data = node->GetData<CPedCreationData>();
			if (data.m_ModelHash && !STREAMING::IS_MODEL_A_PED(data.m_ModelHash))
			{
				LOGF(SYNC, WARNING, "Blocking invalid ped creation model 0x{:X} from {}", data.m_ModelHash, GetSyncingPlayerName());
				SyncBlocked("crash de modelo de NPC invalido");
				QuarantinePlayerSafe(syncingPlayer, "modelo de NPC invalido");
				data.m_ModelHash = "MP_MALE"_J;
				data.m_BannedPed = true;
				return true;
			}

			if (Features::_BlockEntityFlooding.GetState() && syncingPlayer && syncingPlayer != Self::GetPlayer())
			{
				int pid = syncingPlayer.GetId();
				if (pid >= 0 && pid < 32 && g_PedFlood[pid].Exceeded(80, 3))
				{
					SyncBlocked("flood de NPCs");
					return true;
				}
			}
			break;
		}
		case "CAnimalCreationNode"_J:
		{
			auto& data = node->GetData<CAnimalCreationData>();
			if (data.m_ModelHash && !STREAMING::IS_MODEL_A_PED(data.m_ModelHash))
			{
				LOGF(SYNC, WARNING, "Blocking invalid animal creation model 0x{:X} from {}", data.m_ModelHash, GetSyncingPlayerName());
				SyncBlocked("crash de modelo de animal invalido");
				QuarantinePlayerSafe(syncingPlayer, "modelo de animal invalido");
				data.m_ModelHash = "MP_MALE"_J;
				data.m_BannedPed = true;
				return true;
			}
			if (data.m_PopulationType == 10 && Features::_BlockGhostPeds.GetState())
			{
				if (object)
					DeleteSyncObject(object->m_ObjectId);
				return true;
			}
			if (Features::_BlockEntityFlooding.GetState() && syncingPlayer && syncingPlayer != Self::GetPlayer())
			{
				int pid      = syncingPlayer.GetId();
				int maxCount = (data.m_PopulationType == 8) ? 40 : 80;
				if (pid >= 0 && pid < 32 && g_AnimalFlood[pid].Exceeded(maxCount, 3))
				{
					SyncBlocked("flood de animais");
					return true;
				}
			}
			break;
		}
		case "CObjectCreationNode"_J:
		{
			auto& data = node->GetData<CObjectCreationData>();
			if (g_CrashObjects.count(data.m_ModelHash))
			{
				LOGF(SYNC, WARNING, "Blocking crash object creation model 0x{:X} from {}", data.m_ModelHash, GetSyncingPlayerName());
				SyncBlocked("crash de objeto malicioso");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "objeto de crash");
				return true;
			}
			if (data.m_ModelHash && !STREAMING::_IS_MODEL_AN_OBJECT(data.m_ModelHash))
			{
				LOGF(SYNC, WARNING, "Blocking invalid object creation model 0x{:X} from {}", data.m_ModelHash, GetSyncingPlayerName());
				SyncBlocked("crash de modelo de objeto invalido");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "modelo de objeto invalido");
				return true;
			}
			if (g_CageModels.count(data.m_ModelHash))
			{
				auto creator = GetObjectCreator(object);
				if (object)
					DeleteSyncObject(object->m_ObjectId);
				SyncBlocked("jaula/gaiola", creator ? creator : syncingPlayer);
				QuarantinePlayerSafe(creator ? creator : syncingPlayer, "spawn de jaula");
				return true;
			}
			if (Features::_BlockEntityFlooding.GetState() && syncingPlayer && syncingPlayer != Self::GetPlayer())
			{
				int pid = syncingPlayer.GetId();
				if (pid >= 0 && pid < 32 && g_ObjectFlood[pid].Exceeded(60, 3))
				{
					SyncBlocked("flood de objetos");
					return true;
				}
			}
			break;
		}
		case "CPlayerAppearanceNode"_J:
		{
			auto& data = node->GetData<CPlayerAppearanceData>();
			if (data.m_ModelHash && !STREAMING::IS_MODEL_A_PED(data.m_ModelHash))
			{
				LOGF(SYNC, WARNING, "Blocking invalid player appearance model 0x{:X} from {}", data.m_ModelHash, GetSyncingPlayerName());
				SyncBlocked("crash de aparencia invalida");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "aparencia de crash");
				data.m_ModelHash = "MP_MALE"_J;
			}

			if (data.m_ModelHash && (g_FishModels.count(data.m_ModelHash) || g_BirdModels.count(data.m_ModelHash)))
			{
				LOGF(SYNC, WARNING, "Prevented {} from using animal model 0x{:X} to prevent potential task crashes", GetSyncingPlayerName(), data.m_ModelHash);
				data.m_ModelHash = "MP_MALE"_J;
			}

			if (syncingPlayer)
				CheckPlayerModel(syncingPlayer.GetHandle(), data.m_ModelHash);
			break;
		}
		case "CVehicleCreationNode"_J:
		{
			auto& data = node->GetData<CVehicleCreationData>();
			if (data.m_ModelHash && !STREAMING::IS_MODEL_A_VEHICLE(data.m_ModelHash))
			{
				LOGF(SYNC, WARNING, "Blocking invalid vehicle creation model 0x{:X} from {}", data.m_ModelHash, GetSyncingPlayerName());
				SyncBlocked("crash de modelo de veiculo invalido");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "modelo de veiculo invalido");
				return true;
			}

			bool isGiantShip = (data.m_ModelHash == "SHIP_GUAMA02"_J || data.m_ModelHash == "SHIP_NBDGUAMA"_J || data.m_ModelHash == "SHIP_NBDGUAMA2"_J);
			if (syncingPlayer && data.m_PopulationType == 8 && isGiantShip && syncingPlayer.GetData().m_LargeVehicleFloodLimit.Process() && Features::_BlockVehicleFlooding.GetState())
			{
				SyncBlocked("flood de navio gigante");
				QuarantinePlayerSafe(syncingPlayer, "flood de navio gigante");
				return true;
			}

			if (syncingPlayer && syncingPlayer != Self::GetPlayer() && data.m_PopulationType == 8 && Features::_BlockVehicleFlooding.GetState())
			{
				int pid = syncingPlayer.GetId();
				if (pid >= 0 && pid < 32 && g_VehicleFlood[pid].Exceeded(20, 3))
				{
					SyncBlocked("flood de veiculos");
					return true;
				}
			}
			break;
		}
		case "CPhysicalAttachNode"_J:
		{
			auto& data = node->GetData<CPhysicalAttachData>();
			if (data.m_IsAttached && IsLocalProtectedObject(data.m_AttachObjectId) && Features::_BlockAttachments.GetState())
			{
				auto creator = GetObjectCreator(object);
				SyncBlocked("objeto anexado em voce/montaria/veiculo", creator ? creator : syncingPlayer);
				AddSyncingDetection(Detection::TRIED_ATTACH);
				QuarantinePlayerSafe(creator ? creator : syncingPlayer, "anexo forcado");
				if (object)
					DeleteSyncObject(object->m_ObjectId);
				return true;
			}

			if (data.m_IsAttached && object && object->m_ObjectType == (uint16_t)NetObjType::Trailer)
			{
				SyncBlocked("crash de trailer anexado");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "crash de trailer");
				return true;
			}
			break;
		}
		case "CVehicleProximityMigrationNode"_J:
		{
			auto& data = node->GetData<CVehicleProximityMigrationData>();
			if (auto local = Pointers.GetLocalPed(); local && local->m_NetObject)
			{
				bool allowRemoteTp = Features::_AllowRemoteTPs.GetState();
				for (int i = 0; i < 17; i++)
				{
					if (data.m_PassengersActive[i] && data.m_PassengerObjectIds[i] == local->m_NetObject->m_ObjectId && !allowRemoteTp)
					{
						LOGF(SYNC, WARNING, "Blocking vehicle migration that's spuriously added us to the passenger list (seat={}) by {}", i, GetSyncingPlayerName());
						SyncBlocked("teleporte forcado");
						AddSyncingDetection(Detection::REMOTE_TELEPORT);
						QuarantinePlayerSafe(syncingPlayer, "teleporte forcado");
						if (object)
							DeleteSyncObject(object->m_ObjectId);
						return true;
					}
				}
			}
			break;
		}
		case "CPedTaskTreeNode"_J:
		{
			auto& data         = node->GetData<CPedTaskTreeData>();
			const int maxTrees = static_cast<int>(sizeof(data.m_Trees) / sizeof(data.m_Trees[0]));
			const int numTrees = data.GetNumTaskTrees();

			if (numTrees < 0 || numTrees > maxTrees)
			{
				LOGF(SYNC, WARNING, "Blocking out-of-bounds task tree count ({}) from {}", numTrees, GetSyncingPlayerName());
				SyncBlocked("crash de arvore de tarefas (limite)");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "arvore de tarefas invalida");
				return true;
			}

			for (int i = 0; i < numTrees; i++)
			{
				const int maxTasks = static_cast<int>(sizeof(data.m_Trees[i].m_Tasks) / sizeof(data.m_Trees[i].m_Tasks[0]));
				const int numTasks = data.m_Trees[i].m_NumTasks;

				if (numTasks < 0 || numTasks > maxTasks)
				{
					LOGF(SYNC, WARNING, "Blocking out-of-bounds task count ({} in tree {}) from {}", numTasks, i, GetSyncingPlayerName());
					SyncBlocked("crash de estouro de tarefas");
					AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
					QuarantinePlayerSafe(syncingPlayer, "estouro de tarefas");
					return true;
				}

				for (int j = 0; j < numTasks; j++)
				{
					if (data.m_Trees[i].m_Tasks[j].m_TaskType == -1)
					{
						LOGF(SYNC, WARNING, "Blocking null task type (tree={}, task={}) from {}", i, j, GetSyncingPlayerName());
						SyncBlocked("crash de tarefa nula");
						AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
						QuarantinePlayerSafe(syncingPlayer, "tarefa nula");
						return true;
					}

					if (data.m_Trees[i].m_Tasks[j].m_TaskTreeType == 31)
					{
						LOGF(SYNC, WARNING, "Blocking invalid task tree type (tree={}, task={}) from {}", i, j, GetSyncingPlayerName());
						SyncBlocked("crash de arvore de tarefas");
						AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
						QuarantinePlayerSafe(syncingPlayer, "arvore de tarefas corrompida");
						return true;
					}
				}
			}
			break;
		}
		case "CPedAttachNode"_J:
		{
			auto& data = node->GetData<CPedAttachData>();
			if (data.m_IsAttached && IsLocalProtectedObject(data.m_AttachObjectId) && Features::_BlockAttachments.GetState())
			{
				SyncBlocked("NPC/jogador anexado em voce");
				AddSyncingDetection(Detection::TRIED_ATTACH);
				QuarantinePlayerSafe(syncingPlayer, "anexo de ped");
				if (!object)
				{
					return true;
				}
				if (object->m_ObjectType != (int)NetObjType::Player)
				{
					LOGF(SYNC, WARNING, "Deleting ped object {} attached to local entity", object->m_ObjectId);
					DeleteSyncObject(object->m_ObjectId);
					return true;
				}
				else if (syncingPlayer)
				{
					LOGF(SYNC, WARNING, "Player {} has attached themselves to us. Pretending to delete our ped to force detach ourselves on their end", GetSyncingPlayerName());
					Network::ForceRemoveNetworkEntity(Self::GetPed().GetNetworkObjectId(), -1, false, syncingPlayer);
					data.m_IsAttached = false;
				}
			}

			if (data.m_IsAttached && object && object->m_ObjectType == (uint16_t)NetObjType::Trailer)
			{
				SyncBlocked("crash de trailer em NPC");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "crash de trailer em NPC");
				return true;
			}
			break;
		}
		case "CPropSetCreationNode"_J:
		{
			auto& data = node->GetData<CPropSetCreationData>();
			if (data.m_Hash == "pg_veh_privatedining01x_med"_J || data.m_Hash == 0x3701844F || data.m_Type == -1 || STREAMING::IS_MODEL_A_PED(data.m_Hash))
			{
				LOGF(SYNC, WARNING, "Blocking invalid propset model 0x{:X} from {}", data.m_Hash, GetSyncingPlayerName());
				SyncBlocked("crash de propset invalido");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "propset invalido");
				return true;
			}
			break;
		}
		case "CPlayerCreationNode"_J:
		{
			auto& data = node->GetData<CPlayerCreationData>();
			if (!STREAMING::IS_MODEL_A_PED(data.m_Hash))
			{
				LOGF(SYNC, WARNING, "Blocking invalid player creation model 0x{:X} from {}", data.m_Hash, GetSyncingPlayerName());
				SyncBlocked("crash de criacao de jogador");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "criacao de jogador invalida");
				data.m_Hash = "MP_MALE"_J;
			}
			break;
		}
		case "CProjectileCreationNode"_J:
		{
			auto& data = node->GetData<CProjectileCreationData>();
			if (!WEAPON::IS_WEAPON_VALID(data.m_WeaponHash))
			{
				LOGF(SYNC, WARNING, "Blocking projectile with invalid weapon hash 0x{:X} from {}", data.m_WeaponHash, GetSyncingPlayerName());
				SyncBlocked("crash de projetil invalido");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "projetil invalido");
				return true;
			}
			if (!WEAPON::_IS_AMMO_VALID(data.m_AmmoHash))
			{
				LOGF(SYNC, WARNING, "Blocking projectile with invalid ammo hash 0x{:X} from {}", data.m_AmmoHash, GetSyncingPlayerName());
				SyncBlocked("crash de municao invalida");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "municao invalida");
				return true;
			}
			break;
		}
		case "CPlayerGameStateUncommonNode"_J:
		{
			auto& data = node->GetData<CPlayerGameStateUncommonData>();
			if (data.m_IsSpectating && !data.m_IsSpectatingStaticPos)
			{
				auto specObj = Pointers.GetNetObjectById(data.m_SpectatorId);
				if (specObj && ((NetObjType)specObj->m_ObjectType) == NetObjType::Player)
				{
					if (syncingPlayer)
					{
						auto old_spectator                         = syncingPlayer.GetData().m_SpectatingPlayer;
						syncingPlayer.GetData().m_SpectatingPlayer = specObj->m_OwnerId;

						if (old_spectator != syncingPlayer.GetData().m_SpectatingPlayer)
						{
							bool spectating_local = syncingPlayer.GetData().m_SpectatingPlayer == Self::GetPlayer();
							if (spectating_local)
							{
								Notifications::Show("Protecoes",
								    std::format("{} esta assistindo voce", GetSyncingPlayerName()),
								    NotificationType::Warning);
							}

							if (Features::_BlockSpectate.GetState()
							    && (spectating_local || Features::_BlockSpectateSession.GetState())
							    && syncingPlayer.GetData().m_SpectatingPlayer != syncingPlayer)
							{
								Network::ForceRemoveNetworkEntity(
								    syncingPlayer.GetData().m_SpectatingPlayer.GetPed().GetNetworkObjectId(),
								    -1,
								    false,
								    syncingPlayer);
							}
						}

						syncingPlayer.AddDetection(Detection::USED_SPECTATE);
					}
				}
				else
				{
					if (syncingPlayer)
						syncingPlayer.GetData().m_SpectatingPlayer = nullptr;
				}
			}
			else
			{
				if (syncingPlayer)
					syncingPlayer.GetData().m_SpectatingPlayer = nullptr;
			}
			break;
		}
		case "CPickupCreationNode"_J:
		{
			auto& data = node->GetData<CPickupCreationData>();
			if (!OBJECT::_IS_PICKUP_TYPE_VALID(data.m_PickupHash) && !(data.m_PickupHash == 0xFFFFFFFF && data.m_ModelHash == 0) && (data.m_ModelHash != 0 && STREAMING::_IS_MODEL_AN_OBJECT(data.m_ModelHash)))
			{
				LOGF(SYNC, WARNING, "Blocking pickup with invalid hashes (m_PickupHash = 0x{:X}, m_ModelHash = 0x{:X}) from {}", data.m_PickupHash, data.m_ModelHash, GetSyncingPlayerName());
				SyncBlocked("crash de pickup invalido");
				AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
				QuarantinePlayerSafe(syncingPlayer, "pickup invalido");
				return true;
			}
			break;
		}
		case "Node_14359d660"_J:
		{
			auto data = (std::uint64_t)&node->GetData<char>();
			for (int i = 0; i < *(int*)(data + 36); i++)
			{
				if (*(int*)(data + 36ULL * i + 72ULL) < *(int*)(data + 36ULL * i + 64ULL))
				{
					LOGF(SYNC, WARNING, "Blocking wanted data array out of bounds range ({} < {}) from {}", *(int*)(data + 36ULL * i + 72ULL), *(int*)(data + 36ULL * i + 64ULL), GetSyncingPlayerName());
					AddSyncingDetection(Detection::TRIED_CRASH_PLAYER);
					QuarantinePlayerSafe(syncingPlayer, "array wanted corrompido");
					return true;
				}
			}
			break;
		}
		case "CTrainGameStateUncommonNode"_J:
		{
			auto data = (std::uint64_t)&node->GetData<char>();
			if (Pointers.TrainConfigs && *(unsigned char*)(data + 12) >= Pointers.TrainConfigs->m_TrainConfigs.size())
			{
				LOGF(SYNC, WARNING, "Blocking CTrainGameStateUncommonNode out of bounds train config ({} >= {}) from {}", *(unsigned char*)(data + 12), Pointers.TrainConfigs->m_TrainConfigs.size(), GetSyncingPlayerName());
				SyncBlocked("crash de configuracao de trem");
				QuarantinePlayerSafe(syncingPlayer, "configuracao de trem invalida");
				if (object)
					DeleteSyncObjectLater(object->m_ObjectId);
				return true;
			}
			break;
		}
		case "CAnimSceneCreationNode"_J:
		{
			auto& data = node->GetData<CAnimSceneCreationData>();
			if (g_BlacklistedAnimScenes.contains(data.m_AnimDict))
			{
				auto creator = GetObjectCreator(object);
				LOGF(SYNC, WARNING, "Blocking animscene 0x{:X} from {} since it's in the blacklist", data.m_AnimDict, GetSyncingPlayerName());
				SyncBlocked("cena de animacao maliciosa", creator ? creator : syncingPlayer);
				if (object)
					DeleteSyncObject(object->m_ObjectId);
				return true;
			}
			break;
		}
		}

		return false;
	}

	static bool SyncNodeVisitor(CProjectBaseSyncDataNode* node, NetObjType type, rage::netObject* object)
	{
		if (!node)
			return false;

		if (node->IsParentNode())
		{
			for (auto child = node->m_FirstChild; child; child = child->m_NextSibling)
			{
				if (SyncNodeVisitor(reinterpret_cast<CProjectBaseSyncDataNode*>(child), type, object))
					return true;
			}
		}
		else if (node->IsDataNode())
		{
			if (!node->IsActive())
				return false;

			if (YimMenu::Features::_LogClones.GetState())
				LogSyncNode(node, Nodes::Find((uint64_t)node), type, object, YimMenu::Protections::GetSyncingPlayer());
			return ShouldBlockNode(node, Nodes::Find((uint64_t)node), type, object);
		}

		return false;
	}

	bool ShouldBlockSync(rage::netSyncTree* tree, NetObjType type, rage::netObject* object)
	{
		if (!tree)
			return false;

		if (type != NetObjType::Player)
		{
			if (auto syncing = YimMenu::Protections::GetSyncingPlayer();
			    syncing && syncing.IsValid() && syncing != Self::GetPlayer() && !syncing.IsFriend()
			    && IsRidQuarantined(static_cast<std::uint64_t>(syncing.GetRID())))
			{
				return true;
			}
		}

		Nodes::Init();

		if (g_Running && SyncNodeVisitor(reinterpret_cast<CProjectBaseSyncDataNode*>(tree->m_NextSyncNode), type, object))
		{
			return true;
		}

		return false;
	}
}
