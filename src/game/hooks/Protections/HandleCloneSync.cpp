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
	static std::chrono::steady_clock::time_point g_LastSyncNotify[33]{};

	bool CanNotifyCloneSync(int slot)
	{
		if (slot < 0 || slot >= 33)
			slot = 32;
		auto now = std::chrono::steady_clock::now();
		if (std::chrono::duration_cast<std::chrono::seconds>(now - g_LastSyncNotify[slot]).count() < 3)
			return false;
		g_LastSyncNotify[slot] = now;
		return true;
	}
}

namespace YimMenu::Hooks
{
	int Protections::HandleCloneSync(void* mgr, CNetGamePlayer* src, CNetGamePlayer* dst, uint16_t objectType, uint16_t objectId, rage::datBitBuffer* buffer, int a7, int a8, void* a9)
	{
		if (!buffer)
			return 0;

		const char* srcName = (src && src->GetName()) ? src->GetName() : "Desconhecido";
		Player sender(src);
		int notifySlot = sender.IsValid() ? sender.GetId() : 32;

		if (objectType >= static_cast<uint16_t>(NetObjType::Max))
		{
			if (sender.IsValid() && sender != Self::GetPlayer())
			{
				sender.AddDetection(Detection::TRIED_CRASH_PLAYER);
				if (!sender.IsFriend())
					YimMenu::Hooks::Protections::QuarantinePlayerByRid(static_cast<std::uint64_t>(sender.GetRID()), srcName, "sync de tipo invalido");
			}
			return 0;
		}

		if (static_cast<NetObjType>(objectType) != NetObjType::Player
		    && sender.IsValid() && sender != Self::GetPlayer() && !sender.IsFriend()
		    && YimMenu::Hooks::Protections::IsRidQuarantined(static_cast<std::uint64_t>(sender.GetRID())))
		{
			return 0;
		}

		if (Self::GetPed() && Self::GetPed().GetNetworkObjectId() == objectId)
		{
			if (CanNotifyCloneSync(notifySlot))
			{
				Notifications::Show("Protecoes", std::format("Bloqueado crash de sync de {}", srcName), NotificationType::Warning);
			}
			if (sender.IsValid() && sender != Self::GetPlayer())
			{
				sender.AddDetection(Detection::TRIED_CRASH_PLAYER);
				if (!sender.IsFriend())
					YimMenu::Hooks::Protections::QuarantinePlayerByRid(static_cast<std::uint64_t>(sender.GetRID()), srcName, "sync crash no seu personagem");
			}
			return 0;
		}

		if (Self::GetMount() && Self::GetMount().GetNetworkObjectId() == objectId && Self::GetMount().HasControl())
		{
			if (CanNotifyCloneSync(notifySlot))
			{
				Notifications::Show("Protecoes", std::format("Bloqueada expulsao do cavalo por {}", srcName), NotificationType::Warning);
			}
			return 0;
		}

		if (Self::GetVehicle() && Self::GetVehicle().GetNetworkObjectId() == objectId && Self::GetVehicle().HasControl())
		{
			if (CanNotifyCloneSync(notifySlot))
			{
				Notifications::Show("Protecoes", std::format("Bloqueada interferencia no veiculo por {}", srcName), NotificationType::Warning);
			}
			return 0;
		}

		YimMenu::Protections::SetSyncingPlayer(src);
		auto result = BaseHook::Get<Protections::HandleCloneSync, DetourHook<decltype(&Protections::HandleCloneSync)>>()->Original()(mgr, src, dst, objectType, objectId, buffer, a7, a8, a9);
		YimMenu::Protections::SetSyncingPlayer(nullptr);
		return result;
	}
}
