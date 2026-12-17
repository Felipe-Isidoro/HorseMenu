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
#include <network/netObject.hpp>

namespace YimMenu::Hooks::Protections
{
	bool IsRidQuarantined(std::uint64_t rid);
}

namespace YimMenu::Hooks
{
	bool Protections::CanApplyData(rage::netSyncTree* tree, rage::netObject* object)
	{
		if (!tree || !object)
			return false;

		if (object->m_ObjectType >= static_cast<std::uint16_t>(NetObjType::Max))
			return false;

		if (object->m_ObjectType != static_cast<std::uint16_t>(NetObjType::Player))
		{
			if (auto syncing = YimMenu::Protections::GetSyncingPlayer();
			    syncing && syncing.IsValid() && syncing != Self::GetPlayer() && !syncing.IsFriend()
			    && YimMenu::Hooks::Protections::IsRidQuarantined(static_cast<std::uint64_t>(syncing.GetRID())))
			{
				return false;
			}
		}

		if (!BaseHook::Get<Protections::CanApplyData, DetourHook<decltype(&Protections::CanApplyData)>>()->Original()(tree, object))
			return false;

		if (ShouldBlockSync(tree, static_cast<NetObjType>(object->m_ObjectType), object))
			return false;

		return true;
	}
}
