#include "core/commands/BoolCommand.hpp"
#include "core/frontend/Notifications.hpp"
#include "core/hooking/DetourHook.hpp"
#include "core/misc/RateLimiter.hpp"
#include "game/backend/PlayerData.hpp"
#include "game/backend/Players.hpp"
#include "game/backend/Protections.hpp"
#include "game/backend/Self.hpp"
#include "game/hooks/Hooks.hpp"
#include "game/rdr/data/StableEvents.hpp"
#include "game/rdr/data/TickerEvents.hpp"

#include <chrono>
#include <cstdint>
#include <iterator>
#include <network/CNetGamePlayer.hpp>
#include <network/CScriptedGameEvent.hpp>

namespace YimMenu::Hooks::Protections
{
	bool IsRidQuarantined(std::uint64_t rid);
}

namespace
{
	struct ScriptEventFloodTracker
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

	static ScriptEventFloodTracker g_ScriptEventFlood[32]{};
	static std::chrono::steady_clock::time_point g_LastScriptNotify[32]{};

	bool CanNotifyScriptEvent(int playerId)
	{
		if (playerId < 0 || playerId >= 32)
			return true;
		auto now = std::chrono::steady_clock::now();
		if (std::chrono::duration_cast<std::chrono::seconds>(now - g_LastScriptNotify[playerId]).count() < 3)
			return false;
		g_LastScriptNotify[playerId] = now;
		return true;
	}
}

namespace YimMenu::Features
{
	BoolCommand _LogScriptEvents("logtses", "Log Script Events", "Log script events");
	BoolCommand _BlockHonorEvent("blockhonormanipulation", "Block Honor Event", "Blocks all honor manipulation events", true);
	BoolCommand _BlockDefensive("blockdefensive", "Block Force Defensive", "Blocks all force defensive events", true);
	BoolCommand _BlockOffensive("blockoffensive", "Block Force Offensive", "Blocks all force offensive events", true);
	BoolCommand _BlockPressCharges("blockpresscharges", "Block Press Charges", "Blocks all press charges events", true);
	BoolCommand _BlockStartParlay("blockstartparlay", "Block Start Parlay", "Blocks all start parlay events", true);
	BoolCommand _BlockEndParlay("blockendparlay", "Block End Parlay", "Blocks all end parlay events", true);
	BoolCommand _BlockTickerSpam("blocktickerspam", "Block Ticker Spam", "Blocks all ticker message spam events", true);
	BoolCommand _BlockStableEvents("blockstableevents", "Block Stable Events", "Blocks all stable events", true);
	BoolCommand _BlockKickFromMissionLobby("blockkickfrommissionlobby", "Block Kick From Mission Lobby", "Blocks players from kicking you from mission lobbies", true);
	BoolCommand _BlockScriptEventFlood("blockscripteventflood", "Block Script Event Flood", "Blocks rapid script event flooding used to freeze games", true);
}

namespace YimMenu::Hooks
{
	bool Protections::HandleScriptedGameEvent(CScriptedGameEvent* event, CNetGamePlayer* src, CNetGamePlayer* dst)
	{
		if (!event || !src)
			return BaseHook::Get<Protections::HandleScriptedGameEvent, DetourHook<decltype(&Protections::HandleScriptedGameEvent)>>()->Original()(event, src, dst);

		std::size_t argCount = event->m_DataSize / 8;
		if (argCount == 0)
			return true;

		auto getArg = [&](std::size_t idx) -> std::int64_t {
			return (idx < argCount) ? static_cast<std::int64_t>(event->m_Data[idx]) : 0;
		};

		Player sender(src);
		int senderId = sender.IsValid() ? sender.GetId() : -1;

		if (sender.IsValid() && sender != Self::GetPlayer() && !sender.IsFriend()
		    && YimMenu::Hooks::Protections::IsRidQuarantined(static_cast<std::uint64_t>(sender.GetRID())))
		{
			return true;
		}

		if (Features::_BlockScriptEventFlood.GetState() && sender.IsValid() && sender != Self::GetPlayer())
		{
			if (senderId >= 0 && senderId < 32 && g_ScriptEventFlood[senderId].Exceeded(25, 2))
			{
				if (CanNotifyScriptEvent(senderId))
				{
					LOGF(NET_EVENT, WARNING, "Blocked script event flood from {}", src->GetName());
					Notifications::Show("Protecoes", std::format("Bloqueado flood de script de {}", src->GetName()), NotificationType::Warning);
					sender.AddDetection(Detection::MODDER_EVENTS);
				}
				return true;
			}
		}

		if (Features::_LogScriptEvents.GetState())
		{
			std::string script_args = "{ ";
			for (std::size_t i = 0; i < argCount; i++)
			{
				if (i)
					script_args += ", ";

				script_args += std::to_string((int)event->m_Data[i]);
			}
			script_args += " };";

			LOG(VERBOSE) << "Script Event:\n"
			             << "\nPlayer: " << src->GetName() << "\n"
			             << "\n\tArgs: " << script_args << "\n\tScript: " << HEX(event->m_ScriptId.m_ScriptHash)
			             << "\n\tHas Metadata Index: " << (event->m_HasScriptMetadataIdx ? "YES" : "NO")
			             << "\n\tID Overriden: " << (event->m_ScriptIdOverridden ? "YES" : "NO");
		}

		auto evnt_id = static_cast<ScriptEvent>(static_cast<int>(getArg(0)));
		switch (evnt_id)
		{
		case ScriptEvent::SCRIPT_EVENT_PERSONA_HONOR:
		{
			if (getArg(4) == 2 && Features::_BlockHonorEvent.GetState())
			{
				if (CanNotifyScriptEvent(senderId))
					Notifications::Show("Protecoes", std::format("Bloqueada alteracao de honra de {}", src->GetName()), NotificationType::Warning);
				return true;
			}
			break;
		}
		case ScriptEvent::SCRIPT_EVENT_NOTORIETY_FORCE_PASSIVE:
		{
			if (getArg(8) == 2 && Features::_BlockDefensive.GetState())
			{
				if (CanNotifyScriptEvent(senderId))
					Notifications::Show("Protecoes", std::format("Bloqueado modo defensivo forcado de {}", src->GetName()), NotificationType::Warning);
				return true;
			}
			break;
		}
		case ScriptEvent::SCRIPT_EVENT_NOTORIETY_FORCE_NOT_PASSIVE_HORSE:
		{
			if (getArg(1) == Self::GetPlayer().GetId() && Features::_BlockOffensive.GetState())
			{
				if (CanNotifyScriptEvent(senderId))
					Notifications::Show("Protecoes", std::format("Bloqueado modo ofensivo forcado de {}", src->GetName()), NotificationType::Warning);
				return true;
			}
			break;
		}
		case ScriptEvent::SCRIPT_EVENT_NOTORIETY_PRESS_CHARGES:
		{
			if (((getArg(11) && getArg(4) == 2) || getArg(4) == 3) && Features::_BlockPressCharges.GetState())
			{
				if (CanNotifyScriptEvent(senderId))
					Notifications::Show("Protecoes", std::format("Bloqueada denuncia forcada de {}", src->GetName()), NotificationType::Warning);
				return true;
			}
			break;
		}
		case ScriptEvent::SCRIPT_EVENT_PARLAY:
		{
			if (getArg(4) == 3 && Features::_BlockStartParlay.GetState())
			{
				if (CanNotifyScriptEvent(senderId))
					Notifications::Show("Protecoes", std::format("Bloqueada tregua forcada de {}", src->GetName()), NotificationType::Warning);
				return true;
			}
			if (getArg(4) == 5 && Features::_BlockEndParlay.GetState())
			{
				if (CanNotifyScriptEvent(senderId))
					Notifications::Show("Protecoes", std::format("Bloqueado fim de tregua de {}", src->GetName()), NotificationType::Warning);
				return true;
			}
			break;
		}
		case ScriptEvent::SCRIPT_EVENT_TICKER_MESSAGE:
		{
			if (sender.IsValid() && sender.GetData().m_TickerMessageRateLimit.Process() && Features::_BlockTickerSpam.GetState())
			{
				if (sender.GetData().m_TickerMessageRateLimit.ExceededLastProcess())
				{
					LOGF(NET_EVENT, WARNING, "Blocked ticker spam ({}) from {}", getArg(4), src->GetName());
				}
				return true;
			}
			break;
		}
		case ScriptEvent::SCRIPT_EVENT_NET_STABLE:
		{
			if (getArg(1) == Self::GetPlayer().GetId() && Features::_BlockStableEvents.GetState())
			{
				if (CanNotifyScriptEvent(senderId))
					Notifications::Show("Protecoes", std::format("Bloqueado bug de estabulo de {}", src->GetName()), NotificationType::Warning);
				return true;
			}
			break;
		}
		case ScriptEvent::SCRIPT_EVENT_NET_STABLE_MOUNT:
		{
			if (getArg(1) == Self::GetPlayer().GetId() && Features::_BlockStableEvents.GetState())
			{
				if (CanNotifyScriptEvent(senderId))
				{
					auto stableIdx         = getArg(4);
					std::string stableDesc = (stableIdx >= 0 && static_cast<std::size_t>(stableIdx) < std::size(Data::g_StableMountEvent))
					    ? std::string(Data::g_StableMountEvent[stableIdx].second)
					    : std::format("ID {}", stableIdx);

					Notifications::Show("Protecoes",
					    std::format("Bloqueado evento de estabulo de {} ({})", src->GetName(), stableDesc),
					    NotificationType::Warning);
				}
				return true;
			}
			break;
		}
		}

		return BaseHook::Get<Protections::HandleScriptedGameEvent, DetourHook<decltype(&Protections::HandleScriptedGameEvent)>>()->Original()(event, src, dst);
	}
}
