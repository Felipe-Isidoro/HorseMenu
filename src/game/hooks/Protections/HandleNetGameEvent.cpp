#include "core/commands/BoolCommand.hpp"
#include "core/frontend/Notifications.hpp"
#include "core/hooking/DetourHook.hpp"
#include "game/backend/PlayerData.hpp"
#include "game/backend/Players.hpp"
#include "game/backend/Protections.hpp"
#include "game/backend/Self.hpp"
#include "game/hooks/Hooks.hpp"
#include "game/pointers/Pointers.hpp"
#include "game/rdr/Enums.hpp"

#include <chrono>
#include <cstdint>
#include <network/CNetGamePlayer.hpp>
#include <network/netObject.hpp>
#include <network/rlGamerInfo.hpp>
#include <rage/datBitBuffer.hpp>

namespace YimMenu::Hooks::Protections
{
	void QuarantinePlayerByRid(std::uint64_t rid, const char* playerName, const char* reason);
	bool IsRidQuarantined(std::uint64_t rid);
}

namespace
{
	struct NetEventFloodTracker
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

	static NetEventFloodTracker g_EventFlood[32]{};
	static std::chrono::steady_clock::time_point g_LastEventLog[32]{};

	bool CanLogEventFor(int playerId)
	{
		if (playerId < 0 || playerId >= 32)
			return true;
		auto now = std::chrono::steady_clock::now();
		if (std::chrono::duration_cast<std::chrono::seconds>(now - g_LastEventLog[playerId]).count() < 3)
			return false;
		g_LastEventLog[playerId] = now;
		return true;
	}

	bool IsVehicleType(NetObjType type)
	{
		switch (type)
		{
		case NetObjType::Automobile:
		case NetObjType::Bike:
		case NetObjType::Heli:
		case NetObjType::DraftVeh:
		case NetObjType::Boat: return true;
		}

		return false;
	}

	bool IsQuarantinedBlockedEvent(NetEventType type)
	{
		switch (type)
		{
		case NetEventType::REQUEST_CONTROL_EVENT:
		case NetEventType::WEAPON_DAMAGE_EVENT:
		case NetEventType::FIRE_EVENT:
		case NetEventType::FIRE_TRAIL_UPDATE_EVENT:
		case NetEventType::EXPLOSION_EVENT:
		case NetEventType::START_PROJECTILE_EVENT:
		case NetEventType::ALTER_WANTED_LEVEL_EVENT:
		case NetEventType::NETWORK_WANTED_EVENT:
		case NetEventType::RAGDOLL_REQUEST_EVENT:
		case NetEventType::GIVE_PED_SCRIPTED_TASK_EVENT:
		case NetEventType::GIVE_PED_SEQUENCE_TASK_EVENT:
		case NetEventType::NETWORK_CLEAR_PED_TASKS_EVENT:
		case NetEventType::NETWORK_IGNITE_BOMB_EVENT:
		case NetEventType::INCAPACITATED_EXECUTE_EVENT:
		case NetEventType::REQUEST_PHONE_EXPLOSION_EVENT:
		case NetEventType::BLOW_UP_VEHICLE_EVENT:
		case NetEventType::NETWORK_PTFX_EVENT:
		case NetEventType::NETWORK_START_PED_HOGTIE_EVENT:
		case NetEventType::NETWORK_SEND_PED_LASSO_ATTACH_EVENT:
		case NetEventType::NETWORK_BOLAS_HIT_EVENT:
		case NetEventType::SCRIPT_COMMAND_EVENT:
		case NetEventType::NETWORK_KNOCK_PED_OFF_VEHICLE_EVENT:
		case NetEventType::LIGHTNING_EVENT:
			return true;
		default:
			return false;
		}
	}
}

namespace YimMenu::Features
{
	BoolCommand _LogEvents("logevents", "Log Network Events", "Log network events");
	BoolCommand _BlockExplosions("blockexplosions", "Block Explosions", "Blocks all explosion events", true);
	BoolCommand _BlockFire("blockfire", "Block Fire & Lightning", "Blocks fire, fire trails and lightning strike events", true);
	BoolCommand _BlockPtfx("blockptfx", "Block PTFX", "Blocks all particle effect events", true);
	BoolCommand _BlockClearTasks("blockclearpedtasks", "Block Clear Tasks", "Blocks all clear ped tasks events", true);
	BoolCommand _BlockForcedTasks("blockforcedtasks", "Block Forced Tasks & Bolas", "Blocks remote ragdoll, scripted tasks, remote bolas and hogtie events", true);
	BoolCommand _BlockControlHijack("blockcontrolhijack", "Block Control Hijack", "Prevents non-friends from stealing control or blowing up your horse/vehicle", true);
	BoolCommand _BlockWantedEvents("blockwantedevents", "Block Wanted Events", "Blocks remote wanted level manipulation", true);
	BoolCommand _BlockScriptCommand("blockscriptcommand", "Block Remote Native Calls", "Blocks all remote native call events", true);
	BoolCommand _BlockEventFlood("blockeventflood", "Block Network Event Flood", "Blocks rapid network event flooding used to freeze games", true);
}

namespace YimMenu::Hooks
{
	static void LogScriptCommandEvent(Player sender, rage::datBitBuffer& buffer)
	{
		struct ScriptCommandEventData
		{
			bool Active;
			int NumParams;
			std::uint64_t Hash;
			std::uint32_t ScriptHash;
		} datas[8]{};

		std::uint32_t parameters[255]{};

		auto net_id      = buffer.Read<uint16_t>(13);
		auto count       = buffer.Read<int>(3);
		int total_params = 0;

		if (count <= 0 || count > 7)
			return;

		for (int i = 0; i < count; i++)
		{
			datas[i].Hash       = buffer.Read<uint64_t>(64);
			datas[i].NumParams  = buffer.Read<uint32_t>(5);
			datas[i].ScriptHash = buffer.Read<uint32_t>(32);
			total_params += datas[i].NumParams;
		}

		if (total_params < 0 || total_params > 255)
			return;

		for (int i = 0; i < total_params; i++)
		{
			int size = 1;
			bool one = buffer.Read<bool>(1);
			if (!one)
				size = buffer.Read<int>(7);
			if (size <= 0 || size > 64)
				return;
			parameters[i] = static_cast<std::uint32_t>(buffer.Read<uint64_t>(size));
		}

		int global_param_access = 0;
		for (int i = 0; i < count; i++)
		{
			std::ostringstream data;
			data << HEX(datas[i].Hash) << "(";
			for (int j = 0; j < datas[i].NumParams; j++)
			{
				if (global_param_access >= 255)
					break;
				data << std::to_string(parameters[global_param_access]);
				global_param_access++;
				if (j != datas[i].NumParams - 1)
					data << ", ";
			}
			data << ");";
			LOG(WARNING) << sender.GetName() << " tried to execute " << data.str();
		}
	}

	void Protections::HandleNetGameEvent(rage::netEventMgr* eventMgr, CNetGamePlayer* sourcePlayer, CNetGamePlayer* targetPlayer, NetEventType type, int index, int handledBits, std::int16_t unk, rage::datBitBuffer* buffer)
	{
		if (!buffer)
		{
			BaseHook::Get<Protections::HandleNetGameEvent, DetourHook<decltype(&Protections::HandleNetGameEvent)>>()->Original()(eventMgr, sourcePlayer, targetPlayer, type, index, handledBits, unk, buffer);
			return;
		}

		rage::datBitBuffer new_buffer = *buffer;
		Player sender(sourcePlayer);
		int senderId       = sender.IsValid() ? sender.GetId() : -1;
		bool isOtherPlayer = sourcePlayer && sender.IsValid() && sender != Self::GetPlayer();
		bool isFriend      = isOtherPlayer && sender.IsFriend();

		if (Features::_LogEvents.GetState() && sourcePlayer && (int)type < g_NetEventsToString.size())
		{
			LOG(INFO) << "NETWORK_EVENT: " << g_NetEventsToString[(int)type] << " from " << sourcePlayer->GetName();
		}

		if (isOtherPlayer && !isFriend && IsQuarantinedBlockedEvent(type)
		    && YimMenu::Hooks::Protections::IsRidQuarantined(static_cast<std::uint64_t>(sender.GetRID())))
		{
			Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
			return;
		}

		if (Features::_BlockEventFlood.GetState() && isOtherPlayer && type != NetEventType::GIVE_CONTROL_EVENT)
		{
			if (senderId >= 0 && senderId < 32 && g_EventFlood[senderId].Exceeded(60, 2))
			{
				if (CanLogEventFor(senderId))
				{
					LOG(WARNING) << "Blocked network event flood from " << sourcePlayer->GetName();
					Notifications::Show("Protecoes", std::format("Bloqueado flood de eventos de {}", sourcePlayer->GetName()), NotificationType::Warning);
					sender.AddDetection(Detection::MODDER_EVENTS);
				}
				Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
				return;
			}
		}

		if (type == NetEventType::NETWORK_DESTROY_VEHICLE_LOCK_EVENT)
		{
			auto net_id = new_buffer.Read<uint16_t>(13);
			if (auto object = Pointers.GetNetObjectById(net_id))
			{
				if (!IsVehicleType((NetObjType)object->m_ObjectType))
				{
					if (sourcePlayer)
					{
						LOG(WARNING) << "Blocked mismatched destroy vehicle lock event entity from " << sourcePlayer->GetName();
						sender.AddDetection(Detection::TRIED_CRASH_PLAYER);
						if (isOtherPlayer && !isFriend)
							YimMenu::Hooks::Protections::QuarantinePlayerByRid(static_cast<std::uint64_t>(sender.GetRID()), sourcePlayer->GetName(), "evento de trava de veiculo invalido");
					}
					Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
					return;
				}
			}
		}

		if ((type == NetEventType::EXPLOSION_EVENT || type == NetEventType::REQUEST_PHONE_EXPLOSION_EVENT || type == NetEventType::NETWORK_IGNITE_BOMB_EVENT) && sourcePlayer)
		{
			if (Features::_BlockExplosions.GetState()
			    || (sender.IsValid() && sender.GetData().m_BlockExplosions))
			{
				if (CanLogEventFor(senderId))
					LOG(WARNING) << "Blocked explosion from " << sourcePlayer->GetName();
				Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
				return;
			}
		}

		if ((type == NetEventType::FIRE_EVENT || type == NetEventType::FIRE_TRAIL_UPDATE_EVENT || type == NetEventType::LIGHTNING_EVENT) && isOtherPlayer && Features::_BlockFire.GetState())
		{
			if (CanLogEventFor(senderId))
			{
				LOG(WARNING) << "Blocked fire/lightning event from " << sourcePlayer->GetName();
				if (type == NetEventType::LIGHTNING_EVENT)
					Notifications::Show("Protecoes", std::format("Bloqueado raio remoto de {}", sourcePlayer->GetName()), NotificationType::Warning);
			}
			Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
			return;
		}

		if (type == NetEventType::NETWORK_PTFX_EVENT && sourcePlayer)
		{
			if (Features::_BlockPtfx.GetState() || (sender.IsValid() && sender.GetData().m_BlockParticles))
			{
				if (CanLogEventFor(senderId))
					LOG(WARNING) << "Blocked particle effects from " << sourcePlayer->GetName();
				Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
				return;
			}
		}

		if (type == NetEventType::REQUEST_CONTROL_EVENT && isOtherPlayer && Features::_BlockControlHijack.GetState())
		{
			auto net_id       = new_buffer.Read<uint16_t>(13);
			bool isLocalPed   = Self::GetPed() && net_id == Self::GetPed().GetNetworkObjectId();
			bool isLocalMount = Self::GetMount() && net_id == Self::GetMount().GetNetworkObjectId();
			bool isLocalVeh   = Self::GetVehicle() && net_id == Self::GetVehicle().GetNetworkObjectId();

			if (isLocalPed || ((isLocalMount || isLocalVeh) && !isFriend))
			{
				if (CanLogEventFor(senderId))
				{
					LOG(WARNING) << "Blocked control hijack on local entity from " << sourcePlayer->GetName();
					Notifications::Show("Protecoes", std::format("Bloqueado roubo de controle de {}", sourcePlayer->GetName()), NotificationType::Warning);
				}
				Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
				return;
			}
		}

		if ((type == NetEventType::BLOW_UP_VEHICLE_EVENT || type == NetEventType::NETWORK_KNOCK_PED_OFF_VEHICLE_EVENT) && isOtherPlayer && !isFriend && Features::_BlockControlHijack.GetState())
		{
			if (CanLogEventFor(senderId))
			{
				LOG(WARNING) << "Blocked vehicle sabotage event from " << sourcePlayer->GetName();
				Notifications::Show("Protecoes", std::format("Bloqueado ataque ao veiculo/montaria de {}", sourcePlayer->GetName()), NotificationType::Warning);
			}
			Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
			return;
		}

		if (type == NetEventType::NETWORK_CLEAR_PED_TASKS_EVENT && sourcePlayer && Features::_BlockClearTasks.GetState())
		{
			auto net_id       = new_buffer.Read<uint16_t>(13);
			bool isLocalPed   = Self::GetPed() && net_id == Self::GetPed().GetNetworkObjectId();
			bool isLocalMount = Self::GetMount() && net_id == Self::GetMount().GetNetworkObjectId();
			if (isLocalPed || isLocalMount)
			{
				if (CanLogEventFor(senderId))
				{
					LOG(WARNING) << "Blocked clear ped tasks from " << sourcePlayer->GetName();
					Notifications::Show("Protecoes", std::format("Bloqueado congelamento de acoes de {}", sourcePlayer->GetName()), NotificationType::Warning);
				}
				Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
				return;
			}
		}

		if ((type == NetEventType::RAGDOLL_REQUEST_EVENT || type == NetEventType::GIVE_PED_SCRIPTED_TASK_EVENT || type == NetEventType::GIVE_PED_SEQUENCE_TASK_EVENT) && isOtherPlayer && Features::_BlockForcedTasks.GetState())
		{
			auto net_id       = new_buffer.Read<uint16_t>(13);
			bool isLocalPed   = Self::GetPed() && net_id == Self::GetPed().GetNetworkObjectId();
			bool isLocalMount = Self::GetMount() && net_id == Self::GetMount().GetNetworkObjectId();
			if (isLocalPed || isLocalMount)
			{
				if (CanLogEventFor(senderId))
				{
					LOG(WARNING) << "Blocked forced task/ragdoll from " << sourcePlayer->GetName();
					Notifications::Show("Protecoes", std::format("Bloqueada acao/queda forcada de {}", sourcePlayer->GetName()), NotificationType::Warning);
				}
				Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
				return;
			}
		}

		if ((type == NetEventType::NETWORK_BOLAS_HIT_EVENT || type == NetEventType::NETWORK_START_PED_HOGTIE_EVENT || type == NetEventType::INCAPACITATED_EXECUTE_EVENT) && isOtherPlayer && !isFriend && Features::_BlockForcedTasks.GetState())
		{
			if (CanLogEventFor(senderId))
			{
				LOG(WARNING) << "Blocked remote bolas/hogtie/execute from " << sourcePlayer->GetName();
				Notifications::Show("Protecoes", std::format("Bloqueada boleadeira/amarramento de {}", sourcePlayer->GetName()), NotificationType::Warning);
			}
			Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
			return;
		}

		if ((type == NetEventType::ALTER_WANTED_LEVEL_EVENT || type == NetEventType::NETWORK_WANTED_EVENT) && isOtherPlayer && Features::_BlockWantedEvents.GetState())
		{
			if (CanLogEventFor(senderId))
			{
				LOG(WARNING) << "Blocked remote wanted event from " << sourcePlayer->GetName();
				Notifications::Show("Protecoes", std::format("Bloqueado nivel de procurado remoto de {}", sourcePlayer->GetName()), NotificationType::Warning);
			}
			Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
			return;
		}

		if (type == NetEventType::SCRIPT_COMMAND_EVENT && sourcePlayer && Features::_BlockScriptCommand.GetState())
		{
			if (CanLogEventFor(senderId))
			{
				LogScriptCommandEvent(sourcePlayer, new_buffer);
				LOG(WARNING) << "Blocked remote native call from " << sourcePlayer->GetName();
				Notifications::Show("Protecoes", std::format("Bloqueado comando remoto de {}", sourcePlayer->GetName()), NotificationType::Warning);
			}
			Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
			sender.AddDetection(Detection::MODDER_EVENTS);
			if (isOtherPlayer && !isFriend)
				YimMenu::Hooks::Protections::QuarantinePlayerByRid(static_cast<std::uint64_t>(sender.GetRID()), sourcePlayer->GetName(), "execucao remota de comando");
			return;
		}

		if (type == NetEventType::GIVE_CONTROL_EVENT && sourcePlayer)
		{
			YimMenu::Protections::SetSyncingPlayer(sourcePlayer);
		}

		BaseHook::Get<Protections::HandleNetGameEvent, DetourHook<decltype(&Protections::HandleNetGameEvent)>>()->Original()(eventMgr, sourcePlayer, targetPlayer, type, index, handledBits, unk, buffer);
	}
}
