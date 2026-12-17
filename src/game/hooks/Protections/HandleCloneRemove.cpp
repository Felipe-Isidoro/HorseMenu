#include "core/frontend/Notifications.hpp"
#include "core/hooking/DetourHook.hpp"
#include "game/backend/FiberPool.hpp"
#include "game/backend/Players.hpp"
#include "game/backend/Protections.hpp"
#include "game/backend/Self.hpp"
#include "game/hooks/Hooks.hpp"

#include <chrono>
#include <cstdint>
#include <network/CNetGamePlayer.hpp>
#include <player/CPlayerInfo.hpp>

namespace YimMenu::Hooks::Protections
{
	void QuarantinePlayerByRid(std::uint64_t rid, const char* playerName, const char* reason);
}

namespace
{
	static std::chrono::steady_clock::time_point g_LastRemoveNotify[33]{};
	static std::chrono::steady_clock::time_point g_LastForceSync{};

	bool CanNotifyRemove(int slot)
	{
		if (slot < 0 || slot >= 33)
			slot = 32;
		auto now = std::chrono::steady_clock::now();
		if (std::chrono::duration_cast<std::chrono::seconds>(now - g_LastRemoveNotify[slot]).count() < 3)
			return false;
		g_LastRemoveNotify[slot] = now;
		return true;
	}

	bool CanQueueForceSync()
	{
		auto now = std::chrono::steady_clock::now();
		if (std::chrono::duration_cast<std::chrono::seconds>(now - g_LastForceSync).count() < 2)
			return false;
		g_LastForceSync = now;
		return true;
	}
}

namespace YimMenu::Hooks
{
	int Protections::HandleCloneRemove(void* mgr, CNetGamePlayer* sender, CNetGamePlayer* target, uint16_t objectId, int ownershipToken, bool unk)
	{
		const char* srcName = (sender && sender->GetName()) ? sender->GetName() : "Desconhecido";
		Player plyr(sender);
		int notifySlot = plyr.IsValid() ? plyr.GetId() : 32;

		if (Self::GetPed() && Self::GetPed().GetNetworkObjectId() == objectId)
		{
			if (CanNotifyRemove(notifySlot))
			{
				Notifications::Show("Protecoes", std::format("Bloqueado crash de remocao de personagem de {}", srcName), NotificationType::Warning);
			}
			if (plyr.IsValid() && plyr != Self::GetPlayer())
			{
				plyr.AddDetection(Detection::TRIED_CRASH_PLAYER);
				if (!plyr.IsFriend())
					YimMenu::Hooks::Protections::QuarantinePlayerByRid(static_cast<std::uint64_t>(plyr.GetRID()), srcName, "remocao do seu personagem");
			}
			return 0;
		}

		if (Self::GetMount() && Self::GetMount().GetNetworkObjectId() == objectId)
		{
			if (CanQueueForceSync())
			{
				FiberPool::Push([] {
					if (Self::GetMount())
						Self::GetMount().ForceSync();
				});
			}

			if (CanNotifyRemove(notifySlot))
			{
				Notifications::Show("Protecoes", std::format("Bloqueada exclusao do seu cavalo por {}", srcName), NotificationType::Warning);
			}
			return 0;
		}

		if (Self::GetVehicle() && Self::GetVehicle().GetNetworkObjectId() == objectId)
		{
			if (CanQueueForceSync())
			{
				FiberPool::Push([] {
					if (Self::GetVehicle())
						Self::GetVehicle().ForceSync();
				});
			}

			if (CanNotifyRemove(notifySlot))
			{
				Notifications::Show("Protecoes", std::format("Bloqueada exclusao do seu veiculo por {}", srcName), NotificationType::Warning);
			}
			return 0;
		}

		return BaseHook::Get<Protections::HandleCloneRemove, DetourHook<decltype(&Protections::HandleCloneRemove)>>()->Original()(mgr, sender, target, objectId, ownershipToken, unk);
	}
}
