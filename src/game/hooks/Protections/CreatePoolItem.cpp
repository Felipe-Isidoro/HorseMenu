#include "core/frontend/Notifications.hpp"
#include "core/hooking/DetourHook.hpp"
#include "game/hooks/Hooks.hpp"

#include <chrono>

namespace
{
	static std::chrono::steady_clock::time_point g_LastPoolLog{};
}

namespace YimMenu::Hooks
{
	void* Protections::CreatePoolItem(rage::fwBasePool* pool, int size)
	{
		if (!pool)
			return nullptr;

		// pool might not actually be rage::fwBasePool
		if (pool->m_NextSlotIndex == -1)
		{
			auto now = std::chrono::steady_clock::now();
			if (std::chrono::duration_cast<std::chrono::seconds>(now - g_LastPoolLog).count() >= 5)
			{
				g_LastPoolLog     = now;
				auto callerOffset = (__int64)_ReturnAddress() - (__int64)GetModuleHandleA(0);
				LOGF(WARNING, "Pool full! Caller: RDR2.exe+0x{:X}, Size: {}, ItemSize: {}", callerOffset, pool->m_Size, size);
				Notifications::Show("Protecoes", "Limite de entidades atingido (crash de pool bloqueado)", NotificationType::Warning);
			}
			return nullptr;
		}

		return BaseHook::Get<Protections::CreatePoolItem, DetourHook<decltype(&Protections::CreatePoolItem)>>()->Original()(pool, size);
	}
}
