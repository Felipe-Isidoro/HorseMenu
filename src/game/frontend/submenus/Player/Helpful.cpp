#include "Helpful.hpp"
#include "core/frontend/Notifications.hpp"
#include "game/backend/FiberPool.hpp"
#include "game/backend/Players.hpp"
#include "game/rdr/Natives.hpp"
#include "game/rdr/Vehicle.hpp"

namespace YimMenu::Submenus
{
	std::shared_ptr<Category> BuildHelpfulMenu()
	{
		auto menu = std::make_shared<Category>("Ajuda");

		menu->AddItem(std::make_shared<PlayerCommandItem>("spawngoldchest"_J));
		menu->AddItem(std::make_shared<ImGuiItem>([] {
			if (ImGui::Button("Spawnar Carroca de Recompensa"))
			{
				FiberPool::Push([] {
					if (!Players::GetSelected().IsValid() || !Players::GetSelected().GetPed())
						return;

					Vector3 coords = ENTITY::GET_ENTITY_COORDS(Players::GetSelected().GetPed().GetHandle(), true, true);
					float rot      = ENTITY::GET_ENTITY_ROTATION(Players::GetSelected().GetPed().GetHandle(), 0).z;
					Vehicle::Create("wagonarmoured01x"_J, coords, rot);
					Notifications::Show("Carroca Spawnada", "Carroca de Recompensa spawnada para o jogador", NotificationType::Success);
				});
			};

			if (ImGui::Button("Spawnar Carroca de Caca"))
			{
				FiberPool::Push([] {
					if (!Players::GetSelected().IsValid() || !Players::GetSelected().GetPed())
						return;

					int id   = Players::GetSelected().GetId();
					auto ped = PLAYER::GET_PLAYER_PED_SCRIPT_INDEX(id);
					Vector3 dim1, dim2;
					MISC::GET_MODEL_DIMENSIONS(MISC::GET_HASH_KEY("huntercart01"), &dim1, &dim2);
					float offset = dim2.y * 1.6f;

					Vector3 dir = ENTITY::GET_ENTITY_FORWARD_VECTOR(ped);
					Vector3 pos = ENTITY::GET_ENTITY_COORDS(ped, true, true);

					Vehicle::Create("huntercart01"_J,
					    Vector3{pos.x + (dir.x * offset), pos.y + (dir.y * offset), pos.z},
					    ENTITY::GET_ENTITY_ROTATION(ped, 0).z);
					Notifications::Show("Carroca Spawnada", "Carroca de Caca spawnada para o jogador", NotificationType::Success);
				});
			}
		}));

		return menu;
	}
}
