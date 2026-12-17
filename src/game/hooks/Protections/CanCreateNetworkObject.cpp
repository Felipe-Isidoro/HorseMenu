#include "core/commands/BoolCommand.hpp"
#include "core/hooking/DetourHook.hpp"
#include "game/backend/Self.hpp"
#include "game/hooks/Hooks.hpp"
#include "game/pointers/Pointers.hpp"
#include "game/rdr/Pools.hpp"
#include "util/Joaat.hpp"

#include <entity/fwEntity.hpp>
#include <network/netObject.hpp>

namespace YimMenu::Features
{
	BoolCommand _BetterEntityCheck("betterentitycheck", "Better Entity Check (BETA)", "Attempts to fix several entity spawning bugs. This is still experimental, use with caution", true);
}

namespace YimMenu::Hooks
{
	static void DeleteAmbientObjects(rage::fwBasePool* pool, int to_delete)
	{
		if (!pool || to_delete <= 0)
			return;

		for (auto entity : PoolUtils(pool))
		{
			if (entity.IsNetworked() && !entity.IsPlayer() && !entity.IsMissionEntity())
			{
				entity.Delete();
				to_delete--;
			}

			if (to_delete <= 0)
				break;
		}
	}

	bool Protections::CanCreateNetworkObject(NetObjType type, int count, bool mission, bool a4, bool a5)
	{
		if (count <= 0)
			return false;

		if (Features::_BetterEntityCheck.GetState())
		{
			bool is_ped = type == NetObjType::Ped || type == NetObjType::Horse || type == NetObjType::Animal;
			bool is_veh = type == NetObjType::Boat || type == NetObjType::DraftVeh || type == NetObjType::Automobile || type == NetObjType::Heli || type == NetObjType::Submarine;
			bool is_obj = type == NetObjType::Object;

			rage::fwBasePool* pool = nullptr;

			if (is_ped)
				pool = GetPedPool();
			else if (is_veh)
				pool = GetVehiclePool();
			else if (is_obj)
				pool = GetObjectPool();

			if (pool)
			{
				auto can_create_object = BaseHook::Get<Protections::CanCreateNetworkObject, DetourHook<decltype(&Protections::CanCreateNetworkObject)>>()->Original()(type, count, mission, a4, a5) && pool->GetNumFreeSlots() >= count;

				if (can_create_object)
					return true;

				if (!mission)
					return false;

				LOGF(GAME, INFO, "CanCreateNetworkObject: Freeing objects for mission entity");

				DeleteAmbientObjects(pool, count);

				can_create_object = BaseHook::Get<Protections::CanCreateNetworkObject, DetourHook<decltype(&Protections::CanCreateNetworkObject)>>()->Original()(type, count, mission, a4, a5) && pool->GetNumFreeSlots() >= count;

				if (!can_create_object)
				{
					LOGF(GAME, WARNING, "CanCreateNetworkObject: Failed to clear space for mission entity");
					return false;
				}
			}
		}

		if (!BaseHook::Get<Protections::CanCreateNetworkObject, DetourHook<decltype(&Protections::CanCreateNetworkObject)>>()->Original()(type, count, mission, a4, a5))
			return false;

		return true;
	}
}
