#include "Recovery.hpp"

#include "core/commands/BoolCommand.hpp"
#include "core/commands/Commands.hpp"
#include "game/backend/FiberPool.hpp"
#include "game/frontend/items/Items.hpp"
#include "game/rdr/ScriptFunction.hpp"
#include "game/rdr/Scripts.hpp"
#include "util/Rewards.hpp"

namespace YimMenu::Submenus
{

	Recovery::Recovery() :
	    Submenu::Submenu("Recuperacao")
	{
		auto recovery               = std::make_shared<Category>("Recuperacao");
		auto spawnCollectiblesGroup = std::make_shared<Group>("Gerar Colecionaveis");
		auto spawnHerbsGroup        = std::make_shared<Group>("Gerar Ervas");
		auto recoveryOptions        = std::make_shared<Group>("Opcoes");

		static auto recoveryCommand = Commands::GetCommand<BoolCommand>("recoveryenabled"_J);

		spawnCollectiblesGroup->AddItem(std::make_shared<ImGuiItem>([=] {
			if (recoveryCommand->GetState())
			{
				static Rewards::eRewardType selected{};
				std::map<Rewards::eRewardType, std::string> reward_translations = {
				    {Rewards::eRewardType::HEIRLOOMS, "Reliquias de Familia"},
				    {Rewards::eRewardType::COINS, "Moedas"},
				    {Rewards::eRewardType::ALCBOTTLES, "Garrafas de Bebida Antiga"},
				    {Rewards::eRewardType::ARROWHEADS, "Pontas de Flecha"},
				    {Rewards::eRewardType::BRACELETS, "Pulseiras"},
				    {Rewards::eRewardType::EARRINGS, "Brincos"},
				    {Rewards::eRewardType::NECKLACES, "Colares"},
				    {Rewards::eRewardType::RINGS, "Aneis"},
				    {Rewards::eRewardType::TAROTCARDS_CUPS, "Cartas de Taro - Copas"},
				    {Rewards::eRewardType::TAROTCARDS_PENTACLES, "Cartas de Taro - Ouros"},
				    {Rewards::eRewardType::TAROTCARDS_SWORDS, "Cartas de Taro - Espadas"},
				    {Rewards::eRewardType::TAROTCARDS_WANDS, "Cartas de Taro - Paus"},
				    {Rewards::eRewardType::FOSSILS, "Fosseis"},
				    {Rewards::eRewardType::EGGS, "Ovos de Passaro"},
				    {Rewards::eRewardType::TREASURE, "Recompensa de Tesouro"},
				    {Rewards::eRewardType::CAPITALE, "Capitale"},
				    {Rewards::eRewardType::XP, "25K XP"},
				    {Rewards::eRewardType::MOONSHINERXP, "200 XP de Moonshiner"},
				    {Rewards::eRewardType::TRADERXP, "200 XP de Mercador"},
				    {Rewards::eRewardType::COLLECTORXP, "200 XP de Colecionador"},
				    {Rewards::eRewardType::NATURALISTXP, "300 XP de Naturalista"},
				    {Rewards::eRewardType::BOUNTYHUNTERXP, "200 XP de Cacador de Recompensas"},
				    {Rewards::eRewardType::TRADERGOODS, "Mercadorias de Mercador (Max)"},
				};

				if (ImGui::BeginCombo("Recompensas", reward_translations[selected].c_str()))
				{
					for (auto& [type, translation] : reward_translations)
					{
						if (ImGui::Selectable(std::string(translation).c_str(), type == selected, ImGuiSelectableFlags_AllowDoubleClick))
						{
							selected = type;
						}
						if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
						{
							FiberPool::Push([] {
								Rewards::GiveRequestedRewards({selected});
							});
						}
					}
					ImGui::EndCombo();
				}

				if (ImGui::Button("Adicionar Selecionado"))
				{
					FiberPool::Push([] {
						Rewards::GiveRequestedRewards({selected});
					});
				}
			}
			else
			{
				ImGui::Text("Recurso de Recuperacao Restrito");
				ImGui::TextWrapped("O recurso de recuperacao/colecionaveis oferece risco e pode resultar em banimento. Voce e responsavel pelo que fizer com esta funcao. Nenhum desenvolvedor ou a organizacao YimMenu se responsabiliza por danos a sua conta.");
				if (ImGui::Button("Ativar Recuperacao"))
				{
					recoveryCommand->SetState(true);
				}
			}
		}));
		spawnHerbsGroup->AddItem(std::make_shared<ImGuiItem>([=] {
			if (recoveryCommand->GetState())
			{
				static joaat_t selectedHerb = "HERB_LOOT_ALASKAN_GINSENG"_J;
				std::map<joaat_t, std::string> herb_translations = {
				    {"HERB_LOOT_ALASKAN_GINSENG"_J, "Ginseng do Alasca"},
				    {"HERB_LOOT_AMERICAN_GINSENG"_J, "Ginseng Americano"},
				    {"HERB_LOOT_BAY_BOLETE"_J, "Boleto Baio"},
				    {"HERB_LOOT_BLACK_BERRY"_J, "Amora"},
				    {"HERB_LOOT_BLACK_CURRANT"_J, "Groselha Preta"},
				    {"HERB_LOOT_BURDOCK_ROOT"_J, "Raiz de Bardana"},
				    {"HERB_LOOT_CHANTERELLES"_J, "Cantarelos"},
				    {"HERB_LOOT_COMMON_BULRUSH"_J, "Taboa Comum"},
				    {"HERB_LOOT_CREEPING_THYME"_J, "Tomilho Rasteiro"},
				    {"HERB_LOOT_DESERT_SAGE"_J, "Salvia do Deserto"},
				    {"HERB_LOOT_ENGLISH_MACE"_J, "Milefolio Ingles"},
				    {"HERB_LOOT_EVERGREEN_HUCKLEBERRY"_J, "Mirtilo Perene"},
				    {"HERB_LOOT_GOLDEN_CURRANT"_J, "Groselha Dourada"},
				    {"HERB_LOOT_HUMMINGBIRD_SAGE"_J, "Salvia Beija-Flor"},
				    {"HERB_LOOT_INDIAN_TOBACCO"_J, "Tabaco Indigena"},
				    {"HERB_LOOT_MILKWEED"_J, "Asclepia"},
				    {"HERB_LOOT_OLEANDER_SAGE"_J, "Salvia Espirradeira"},
				    {"HERB_LOOT_OREGANO"_J, "Oregano"},
				    {"HERB_LOOT_PARASOL_MUSHROOM"_J, "Cogumelo Guarda-Sol"},
				    {"HERB_LOOT_PRAIRIE_POPPY"_J, "Papoula da Pradaria"},
				    {"HERB_LOOT_RAMS_HEAD"_J, "Cabeca de Carneiro"},
				    {"HERB_LOOT_RED_RASPBERRY"_J, "Framboesa Vermelha"},
				    {"HERB_LOOT_RED_SAGE"_J, "Salvia Vermelha"},
				    {"HERB_LOOT_VANILLA_FLOWER"_J, "Flor de Baunilha"},
				    {"HERB_LOOT_VIOLET_SNOWDROP"_J, "Campainha Violeta"},
				    {"HERB_LOOT_WILD_CARROTS"_J, "Cenouras Selvagens"},
				    {"HERB_LOOT_WILD_FEVERFEW"_J, "Matricaria Selvagem"},
				    {"HERB_LOOT_WILD_MINT"_J, "Hortela Selvagem"},
				    {"HERB_LOOT_WINTERGREEN_BERRY"_J, "Baga de Gaulteira"},
				    {"HERB_LOOT_YARROW"_J, "Mil-Folhas"},
				    {"HERB_LOOT_AGARITA"_J, "Agarita"},
				    {"HERB_LOOT_BITTERWEED"_J, "Erva-Amarga"},
				    {"HERB_LOOT_BLUE_BONNET"_J, "Tremoco Azul"},
				    {"HERB_LOOT_BLOOD_FLOWER"_J, "Flor de Sangue"},
				    {"HERB_LOOT_CARDINAL_FLOWER"_J, "Flor Cardeal"},
				    {"HERB_LOOT_CHOCOLATE_DAISY"_J, "Margarida Chocolate"},
				    {"HERB_LOOT_CREEK_PLUM"_J, "Ameixa do Riacho"},
				    {"HERB_LOOT_RHUBARB"_J, "Ruibarbo"},
				    {"HERB_LOOT_WISTERIA"_J, "Glicinia"},
				    {"HERB_LOOT_HARRIETUM"_J, "Harrietum Officinalis"},
				};
				if (ImGui::BeginCombo("Ervas", herb_translations[selectedHerb].c_str()))
				{
					for (auto& [herb, translation] : herb_translations)
					{
						if (ImGui::Selectable(std::string(translation).c_str(), herb == selectedHerb))
						{
							selectedHerb = herb;
						}
					}
					ImGui::EndCombo();
				}

				static int amount = 1;
				ImGui::SliderInt("Quantidade", &amount, 1, 10);

				if (ImGui::Button("Dar Selecionada"))
				{
					FiberPool::Push([] {
						if (!Scripts::RequestScript("interactive_campfire"_J))
							return;

						for (int i = 0; i < amount; i++)
							ScriptFunctions::GiveLootTableAward.StaticCall(selectedHerb, 0);
					});
				}
			}
		}));
		recoveryOptions->AddItem(std::make_shared<BoolCommandItem>("unlimiteditems"_J, "Itens Ilimitados"));
		recovery->AddItem(spawnCollectiblesGroup);
		recovery->AddItem(spawnHerbsGroup);
		recovery->AddItem(recoveryOptions);

		AddCategory(std::move(recovery));
	}
}
