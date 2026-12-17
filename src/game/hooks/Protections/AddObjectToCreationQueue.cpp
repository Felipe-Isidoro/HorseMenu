#include "core/hooking/DetourHook.hpp"
#include "game/backend/Players.hpp"
#include "game/backend/Protections.hpp"
#include "game/backend/Self.hpp"
#include "game/hooks/Hooks.hpp"
#include "game/pointers/Pointers.hpp"
#include "game/rdr/Enums.hpp"
#include "game/rdr/Nodes.hpp"
#include "util/Joaat.hpp"

#include <cstdint>
#include <network/CNetGamePlayer.hpp>
#include <network/netObject.hpp>

namespace YimMenu::Hooks::Protections
{
	void QuarantinePlayerByRid(std::uint64_t rid, const char* playerName, const char* reason);
	bool IsRidQuarantined(std::uint64_t rid);
}

namespace YimMenu::Hooks
{
	int Protections::AddObjectToCreationQueue(void* mgr, CNetGamePlayer* src, CNetGamePlayer* dst, NetObjType type, std::uint16_t net_id, int flags, void* a7, void* guid, int a9)
	{
		if (static_cast<std::uint16_t>(type) >= static_cast<std::uint16_t>(NetObjType::Max))
		{
			if (src)
			{
				Player sender(src);
				if (sender.IsValid() && sender != Self::GetPlayer())
				{
					sender.AddDetection(Detection::TRIED_CRASH_PLAYER);
					if (!sender.IsFriend())
						YimMenu::Hooks::Protections::QuarantinePlayerByRid(static_cast<std::uint64_t>(sender.GetRID()), sender.GetName(), "tipo de objeto invalido na fila");
				}
			}
			return 0;
		}

		if (src && type != NetObjType::Player)
		{
			Player sender(src);
			if (sender.IsValid() && sender != Self::GetPlayer() && !sender.IsFriend()
			    && YimMenu::Hooks::Protections::IsRidQuarantined(static_cast<std::uint64_t>(sender.GetRID())))
			{
				return 0;
			}
		}

		YimMenu::Protections::SetSyncingPlayer(src);

		auto syncTree = Pointers.GetSyncTreeForType(nullptr, static_cast<uint16_t>(type));
		if (!syncTree || ShouldBlockSync(syncTree, type, nullptr))
		{
			YimMenu::Protections::SetSyncingPlayer(nullptr);
			return 0;
		}

		YimMenu::Protections::SetSyncingPlayer(nullptr);

		return BaseHook::Get<Protections::AddObjectToCreationQueue, DetourHook<decltype(&Protections::AddObjectToCreationQueue)>>()->Original()(mgr, src, dst, type, net_id, flags, a7, guid, a9);
	}
}
