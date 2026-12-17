#include "core/commands/BoolCommand.hpp"
#include "core/frontend/Notifications.hpp"
#include "core/hooking/DetourHook.hpp"
#include "game/hooks/Hooks.hpp"
#include "game/rdr/Enums.hpp"
#include "util/Joaat.hpp"

#include <chrono>
#include <cstring>
#include <network/rlGamerInfo.hpp>
#include <nlohmann/json.hpp>

namespace
{
	static std::chrono::steady_clock::time_point g_PresenceWindowStart{};
	static int g_PresenceCount = 0;
	static std::chrono::steady_clock::time_point g_LastPresenceNotify{};

	bool CanNotifyPresence()
	{
		auto now = std::chrono::steady_clock::now();
		if (std::chrono::duration_cast<std::chrono::seconds>(now - g_LastPresenceNotify).count() < 3)
			return false;
		g_LastPresenceNotify = now;
		return true;
	}

	bool IsPresenceFlooded()
	{
		auto now = std::chrono::steady_clock::now();
		if (g_PresenceCount == 0 || std::chrono::duration_cast<std::chrono::seconds>(now - g_PresenceWindowStart).count() >= 2)
		{
			g_PresenceWindowStart = now;
			g_PresenceCount       = 1;
			return false;
		}
		g_PresenceCount++;
		return g_PresenceCount > 25;
	}
}

namespace YimMenu::Features
{
	BoolCommand _LogPresenceEvents{"logpresenceevents", "Log Presence Events", "Logs Presence Events"};
	BoolCommand _BlockPresenceAbuse{"blockpresenceabuse", "Block Presence Abuse", "Blocks malformed or flooded presence events", true};
}

namespace YimMenu::Hooks
{
	void Protections::HandlePresenceEvent(int localGamerIndex, __int64 data, __int64 source)
	{
		if (!data)
			return;

		const auto payload = *(char**)(data + 8);
		if (!payload)
			return;

		if (Features::_BlockPresenceAbuse.GetState())
		{
			if (IsPresenceFlooded())
			{
				if (CanNotifyPresence())
				{
					LOG(WARNING) << "Blocked presence event flood";
					Notifications::Show("Protecoes", "Bloqueado flood de eventos de presenca", NotificationType::Warning);
				}
				return;
			}

			constexpr std::size_t maxPayloadLen = 8192;
			if (strnlen(payload, maxPayloadLen) >= maxPayloadLen)
			{
				if (CanNotifyPresence())
				{
					LOG(WARNING) << "Blocked oversized presence payload";
					Notifications::Show("Protecoes", "Bloqueado pacote de presenca gigante", NotificationType::Warning);
				}
				return;
			}

			if (payload[0] == '{')
			{
				auto parsed = nlohmann::json::parse(payload, nullptr, false);
				if (parsed.is_discarded())
				{
					if (CanNotifyPresence())
					{
						LOG(WARNING) << "Blocked malformed JSON presence event";
						Notifications::Show("Protecoes", "Bloqueado evento de presenca corrompido", NotificationType::Warning);
					}
					return;
				}
			}
		}

		if (Features::_LogPresenceEvents.GetState())
		{
			LOG(VERBOSE) << "HandlePresenceEvent :: " << payload;
		}

		BaseHook::Get<Protections::HandlePresenceEvent, DetourHook<decltype(&Protections::HandlePresenceEvent)>>()->Original()(localGamerIndex, data, source);
	}
}
