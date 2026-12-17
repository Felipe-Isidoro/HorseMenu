#include "core/commands/BoolCommand.hpp"
#include "core/frontend/Notifications.hpp"
#include "core/hooking/DetourHook.hpp"
#include "game/backend/Players.hpp"
#include "game/backend/Protections.hpp"
#include "game/backend/Self.hpp"
#include "game/hooks/Hooks.hpp"
#include "game/pointers/Pointers.hpp"
#include "game/rdr/Enums.hpp"

#include <chrono>
#include <cstdint>
#include <network/CNetGamePlayer.hpp>

namespace YimMenu::Hooks::Protections
{
	void QuarantinePlayerByRid(std::uint64_t rid, const char* playerName, const char* reason);
	bool IsRidQuarantined(std::uint64_t rid);
}

namespace
{
	struct CloneFloodTracker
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

	static CloneFloodTracker g_CloneFlood[32]{};
	static std::chrono::steady_clock::time_point g_LastCloneNotify[32]{};
}

namespace YimMenu::Features
{
	BoolCommand _BlockCloneFlood("blockcloneflood", "Block Clone Flood", "Blocks rapid entity clone creation bursts used to freeze games", true);
}

namespace YimMenu::Hooks
{
	int Protections::HandleCloneCreate(void* mgr, CNetGamePlayer* sender, uint16_t objectType, uint16_t objectId, int flags, void* guid, rage::datBitBuffer* buffer, int a8, int a9, bool isQueued)
	{
		if (objectType >= static_cast<uint16_t>(NetObjType::Max))
		{
			if (sender)
			{
				Player player(sender);
				if (player.IsValid() && player != Self::GetPlayer())
				{
					player.AddDetection(Detection::TRIED_CRASH_PLAYER);
					if (!player.IsFriend())
						YimMenu::Hooks::Protections::QuarantinePlayerByRid(static_cast<std::uint64_t>(player.GetRID()), sender->GetName(), "tipo de clone invalido");
				}
			}
			return 0;
		}

		if (sender && static_cast<NetObjType>(objectType) != NetObjType::Player)
		{
			Player player(sender);
			if (player.IsValid() && player != Self::GetPlayer())
			{
				if (!player.IsFriend() && YimMenu::Hooks::Protections::IsRidQuarantined(static_cast<std::uint64_t>(player.GetRID())))
				{
					return 0;
				}

				if (Features::_BlockCloneFlood.GetState())
				{
					int id = player.GetId();
					if (id >= 0 && id < 32 && g_CloneFlood[id].Exceeded(65, 2))
					{
						auto now = std::chrono::steady_clock::now();
						if (std::chrono::duration_cast<std::chrono::seconds>(now - g_LastCloneNotify[id]).count() >= 5)
						{
							g_LastCloneNotify[id] = now;
							LOG(WARNING) << "Blocked clone flood from " << sender->GetName();
							Notifications::Show("Protecoes", std::format("Bloqueado flood de entidades de {}", sender->GetName()), NotificationType::Warning);
						}
						return 0;
					}
				}
			}
		}

		YimMenu::Protections::SetSyncingPlayer(sender);
		auto ret = BaseHook::Get<Protections::HandleCloneCreate, DetourHook<decltype(&Protections::HandleCloneCreate)>>()->Original()(mgr, sender, objectType, objectId, flags, guid, buffer, a8, a9, isQueued);
		YimMenu::Protections::SetSyncingPlayer(nullptr);

		if (ret == 6)
			ret = 0;

		return ret;
	}
}
