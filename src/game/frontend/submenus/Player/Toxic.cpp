#include "Toxic.hpp"

namespace YimMenu::Submenus
{
	std::shared_ptr<Category> BuildToxicMenu()
	{
		auto menu = std::make_shared<Category>("Toxico");

		auto general = std::make_shared<Group>("Geral");
		general->AddItem(std::make_shared<PlayerCommandItem>("kill"_J));
		general->AddItem(std::make_shared<PlayerCommandItem>("explode"_J));
		general->AddItem(std::make_shared<PlayerCommandItem>("lightning"_J));
		general->AddItem(std::make_shared<PlayerCommandItem>("defensive"_J));
		general->AddItem(std::make_shared<PlayerCommandItem>("offensive"_J));
		general->AddItem(std::make_shared<PlayerCommandItem>("remotebolas"_J));

		auto events = std::make_shared<Group>("Eventos");
		events->AddItem(std::make_shared<PlayerCommandItem>("maxhonor"_J));
		events->AddItem(std::make_shared<PlayerCommandItem>("minhonor"_J));
		events->AddItem(std::make_shared<PlayerCommandItem>("startparlay"_J));
		events->AddItem(std::make_shared<PlayerCommandItem>("endparlay"_J));
		events->AddItem(std::make_shared<PlayerCommandItem>("increasebounty"_J));
		events->AddItem(std::make_shared<PlayerCommandItem>("sendticker"_J));
		events->AddItem(std::make_shared<ListCommandItem>("tickermessage"_J, "Mensagem"));
		events->AddItem(std::make_shared<PlayerCommandItem>("sendstablemountevent"_J));
		events->AddItem(std::make_shared<ListCommandItem>("mountinstance"_J, "Instancia"));
		events->AddItem(std::make_shared<ListCommandItem>("stablemountevent"_J, "Evento"));

		auto mount = std::make_shared<Group>("Montaria");
		mount->AddItem(std::make_shared<PlayerCommandItem>("kickhorse"_J));
		mount->AddItem(std::make_shared<PlayerCommandItem>("deletehorse"_J));

		auto vehicle = std::make_shared<Group>("Veiculo");
		vehicle->AddItem(std::make_shared<PlayerCommandItem>("deletevehicle"_J));

		menu->AddItem(general);
		menu->AddItem(events);
		menu->AddItem(mount);
		menu->AddItem(vehicle);

		return menu;
	}
}
