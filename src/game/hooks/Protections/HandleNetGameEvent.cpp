#include "core/commands/BoolCommand.hpp"
#include "core/frontend/Notifications.hpp"
#include "core/hooking/DetourHook.hpp"
#include "game/backend/PlayerData.hpp"
#include "game/backend/Protections.hpp"
#include "game/backend/Self.hpp"
#include "game/hooks/Hooks.hpp"
#include "game/pointers/Pointers.hpp"
#include "game/rdr/Enums.hpp"

#include <chrono>
#include <network/CNetGamePlayer.hpp>
#include <network/netObject.hpp>
#include <network/rlGamerInfo.hpp>
#include <rage/datBitBuffer.hpp>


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
}

namespace YimMenu::Features
{
	BoolCommand _LogEvents("logevents", "Log Network Events", "Log network events");
	BoolCommand _BlockExplosions("blockexplosions", "Block Explosions", "Blocks all explosion events", true);
	BoolCommand _BlockPtfx("blockptfx", "Block PTFX", "Blocks all particle effect events", true);
	BoolCommand _BlockClearTasks("blockclearpedtasks", "Block Clear Tasks", "Blocks all clear ped tasks events", true);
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
		int senderId = sender.IsValid() ? sender.GetId() : -1;

		if (Features::_LogEvents.GetState() && sourcePlayer && (int)type < g_NetEventsToString.size())
		{
			LOG(INFO) << "NETWORK_EVENT: " << g_NetEventsToString[(int)type] << " from " << sourcePlayer->GetName();
		}

		if (Features::_BlockEventFlood.GetState() && sourcePlayer && sender.IsValid() && sender != Self::GetPlayer() && type != NetEventType::GIVE_CONTROL_EVENT)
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
					}
					Pointers.SendEventAck(eventMgr, nullptr, sourcePlayer, targetPlayer, index, handledBits);
					return;
				}
			}
		}

		if (type == NetEventType::EXPLOSION_EVENT && sourcePlayer)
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
			return;
		}

		if (type == NetEventType::GIVE_CONTROL_EVENT && sourcePlayer)
		{
			YimMenu::Protections::SetSyncingPlayer(sourcePlayer);
		}

		BaseHook::Get<Protections::HandleNetGameEvent, DetourHook<decltype(&Protections::HandleNetGameEvent)>>()->Original()(eventMgr, sourcePlayer, targetPlayer, type, index, handledBits, unk, buffer);
	}
}
