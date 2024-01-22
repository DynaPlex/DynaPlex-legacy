#include "policies.h"
#include "mdp.h"
#include "dynaplex/error.h"
#include <algorithm>
#include <numeric>
#include <vector>
namespace DynaPlex::Models {
	namespace lot_sizing /*keep this namespace name in line with the name space in which the mdp corresponding to this policy is defined*/
	{

		//MDP and State refer to the specific ones defined in current namespace
		AMBSPolicy::AMBSPolicy(std::shared_ptr<const MDP> mdp, const DynaPlex::VarGroup& config)
			:mdp{ mdp }
		{
			
		}

		int64_t AMBSPolicy::GetAction(const MDP::State& state) const
		{
			MDP::ActionClass actionSelected{};
			int64_t actionIndex;
			// If you're in a product selection state you can choose action Pass or ProductSelection
			if (state.cat.Index() == 0) // 0 = product selection
			{
				int64_t totalPlanRemaining = std::accumulate(state.production_plan_AMBS.begin(), state.production_plan_AMBS.end(), 0);
				if (totalPlanRemaining == 0)
				{ // just choose a product for setup or pass
					if (state.last_product_AMBS == state.product_currently_set_up)
					{ // if there is no more production planned and you're already set up on the last product, choose Pass
						actionSelected.type = MDP::ActionType::Pass;
						actionSelected.number = 0;
						actionIndex = mdp->nrProducts;
					}
					else
					{ // if there is no more production planned, only a final setup, choose last product
						actionSelected.type = MDP::ActionType::ProductSelection;
						actionSelected.number = state.last_product_AMBS;
						actionIndex = state.last_product_AMBS;
					}
				}
				else
				{ // we have to choose a product to produce
					// check which products are still allowed (not being the last product)
					std::vector<int64_t> productsAllowed;
					for (int64_t i = 0; i < mdp->nrProducts; i++) {
						if (state.production_plan_AMBS[i] > 0 && i != state.last_product_AMBS)
						{
							productsAllowed.push_back(i);
						}
					}

					if (productsAllowed.size() == 0)
					{ // if there is no middle product with positive quantity remaining, it is time for the last one
						actionSelected.type = MDP::ActionType::ProductSelection;
						actionSelected.number = state.last_product_AMBS;
					}
					else
					{ // check if we still need to produce something for currently set up product
						auto it_setup = std::find(productsAllowed.begin(), productsAllowed.end(), state.product_currently_set_up);

						if (it_setup != productsAllowed.end())
						{ // if yes we select currently set up product
							actionSelected.type = MDP::ActionType::ProductSelection;
							actionSelected.number = state.product_currently_set_up;
						}
						else
						{ // if no we select first allowed product
							actionSelected.type = MDP::ActionType::ProductSelection;
							actionSelected.number = productsAllowed[0];
						}
					}
					actionIndex = actionSelected.number;
				}
			}
			else if (state.cat.Index() == 1) // 1 = quantity decision
			{
				actionSelected.type = MDP::ActionType::QuantitySelection;
				int64_t productionQuantity = state.production_plan_AMBS[state.product_currently_set_up];
				//actionSelected.number = productionQuantity;
				std::vector<int64_t> actionQuantities(mdp->ActionsList.begin() + mdp->nrProducts + 1, mdp->ActionsList.end());
				// make sure that the production quantity is rounded to the nearest integer that is possible
				if (productionQuantity <= 20)
				{
					actionSelected.number = productionQuantity;
				}
				else
				{
					int64_t chosenIndex = 20;
					// chose the first index where the quantity >= productionQuantity
					for (int64_t i = 21; i < actionQuantities.size(); i++) {
						if (actionQuantities[i - 1] < productionQuantity && actionQuantities[i] >= productionQuantity)
						{
							chosenIndex = i;
							break;
						}

					}
					actionSelected.number = chosenIndex;
				}
				actionIndex = actionSelected.number + mdp->nrProducts;
			}
			else
			{
				throw  DynaPlex::Error("lot_sizing :: trying to get AMBS action while not in action state");
			}
			/*
			// Now find the index of this action
			auto action_it = std::find_if(mdp->actions.begin(), mdp->actions.end(), [&](const MDP::ActionClass& action) {
				return action.type == actionSelected.type && action.number == actionSelected.number;
				});
			
			int64_t index_action;
			if (action_it != mdp->actions.end()) 
			{
				// Calculate the index by subtracting the begin iterator
				index_action = std::distance(mdp->actions.begin(), action_it);
				std::cout << "found action in list" << std::endl;
			}
			else 
			{
				std::cout << "haven't found action in list" << std::endl;
				throw  DynaPlex::Error("lot_sizing :: calculated AMBS action is not found in MDP actions");
			}
			*/
			return actionIndex;
		}

		//MDP and State refer to the specific ones defined in current namespace
		AMBSLitePolicy::AMBSLitePolicy(std::shared_ptr<const MDP> mdp, const DynaPlex::VarGroup& config)
			:mdp{ mdp }
		{
			config.GetOrDefault("backorder_threshold", backorder_threshold, 0.2);
			config.GetOrDefault("inventory_threshold", inventory_threshold, 0.2);
			config.GetOrDefault("setup_threshold", setup_threshold, 0.2);
		}

		int64_t AMBSLitePolicy::GetAction(const MDP::State& state) const
		{
			MDP::ActionClass actionSelected{};
			int64_t actionIndex = -1;
			// If you're in a product selection state you can choose action Pass or ProductSelection
			if (state.cat.Index() == 0) // 0 = product selection
			{ // if you are still allowed to do a setup, check if any item should be produced due to its expected backorders

				if (state.new_setups.size() < setup_threshold)
				{
					std::vector<int64_t> products_not_produced_yet; // economic order quantity per sku
					std::vector<double> ebo_exceeded_sku;
					ebo_exceeded_sku.reserve(mdp->nrProducts);

					// compute economic order quantities and associated costs per product, needed to determine threshold
					// also compute demand distributions to avoid recomputing this at each step
					for (int64_t i = 0; i < mdp->nrProducts; i++) {
						auto& product = state.SKUs[i];

						// determine economic order quantities
						if (product.production_quantity == 0)
						{
							products_not_produced_yet.push_back(i);
							int64_t eoq = static_cast<int64_t>(std::ceil(std::sqrt(2 * product.forecasted_demand * mdp->setupCost / mdp->holdingCost)));

							// determine potential eoq costs
							double eoq_costs = mdp->setupCost * product.forecasted_demand / eoq + mdp->holdingCost * eoq / 2;

							// determine demand distributions
							DynaPlex::DiscreteDist sku_demand_dist = DynaPlex::DiscreteDist::GetAdanEenigeResingDist(product.forecasted_demand,
								product.forecasted_deviation);

							double expected_backorders = mdp->CalculateExpectedBacklogCosts(product.inventory_level, sku_demand_dist.QuantityProbabilities());
							double backorders_exceeding_threshold = std::max(expected_backorders - backorder_threshold * eoq_costs, 0.0);
							ebo_exceeded_sku.push_back(backorders_exceeding_threshold);
						}
						else
						{
							ebo_exceeded_sku.push_back(0.0);
						}
					}

					if (products_not_produced_yet.size() == 0)
					{ // If apparently every product is already produced
						actionSelected.type = MDP::ActionType::Pass;
						actionSelected.number = 0;
						actionIndex = mdp->nrProducts;
					}
					else
					{
						// if there is a product that exceeds the backorder cost threshold, produce it
						if (*std::max_element(ebo_exceeded_sku.begin(), ebo_exceeded_sku.end()) > 0.0)
						{
							// find the product with largest gap to threshold
							auto maxElementIterator = std::max_element(ebo_exceeded_sku.begin(), ebo_exceeded_sku.end());
							int64_t product_with_largest_gap = std::distance(ebo_exceeded_sku.begin(), maxElementIterator);

							actionSelected.type = MDP::ActionType::ProductSelection;
							actionSelected.number = product_with_largest_gap;
							actionIndex = product_with_largest_gap;
						}
					}
				}

				// produce currently set up product if it hasn't been produced yet and no backorders needed
				if (actionIndex == -1)
				{ // only produce the currently produced item until max, if it hasn't been produced yet
					auto& product = state.SKUs[state.product_currently_set_up];
					int64_t eoq = static_cast<int64_t>(std::ceil(std::sqrt(2 * product.forecasted_demand * mdp->setupCost / mdp->holdingCost)));
					if (product.production_quantity == 0)
					{
						if (product.inventory_level + 1 < inventory_threshold * static_cast<double>(eoq))
						{
							actionSelected.type = MDP::ActionType::ProductSelection;
							actionSelected.number = state.product_currently_set_up;
							actionIndex = state.product_currently_set_up;
						}
					}
				}

				// nothing new to be produced, go to next period.
				if (actionIndex == -1)
				{
					actionSelected.type = MDP::ActionType::Pass;
					actionSelected.number = 0;
					actionIndex = mdp->nrProducts;
				}
			}
			else // we are in quantity decision state
			{
				actionSelected.number = 0;
				int64_t remainingCapacity = mdp->capacity - state.used_capacity;
				int64_t productionQuantity = 0;
				auto& product = state.SKUs[state.product_currently_set_up];
				int64_t eoq = static_cast<int64_t>(std::ceil(std::sqrt(2 * product.forecasted_demand * mdp->setupCost / mdp->holdingCost)));
				while (remainingCapacity > 0)
				{
					if (product.inventory_level + productionQuantity + 1 < inventory_threshold * static_cast<double>(eoq))
					{
						productionQuantity++;
						remainingCapacity--;
					}
					else 
					{ // somehow we have to produce due to backorders, but we're already at max inventory
						// determine potential eoq costs
						double eoq_costs = mdp->setupCost * product.forecasted_demand / eoq + mdp->holdingCost * eoq / 2;

						// determine demand distributions
						DynaPlex::DiscreteDist sku_demand_dist = DynaPlex::DiscreteDist::GetAdanEenigeResingDist(product.forecasted_demand,
							product.forecasted_deviation);

						double expected_backorders = mdp->CalculateExpectedBacklogCosts(product.inventory_level + productionQuantity, sku_demand_dist.QuantityProbabilities());
						double backorders_exceeding_threshold = std::max(expected_backorders - backorder_threshold * eoq_costs, 0.0);
						if (backorders_exceeding_threshold > 0.0)
						{
							productionQuantity++;
							remainingCapacity--;
						}
						else
						{
							break;
						}
					}
				}
				std::vector<int64_t> actionQuantities(mdp->ActionsList.begin() + mdp->nrProducts + 1, mdp->ActionsList.end());
				// make sure that the production quantity is rounded to the nearest integer that is possible
				if (productionQuantity <= 60)
				{
					actionSelected.number = productionQuantity;
				}
				else
				{
					int64_t ClosestIndex = 60;
					for (int64_t i = 61; i < actionQuantities.size(); i++) {
						if (actionQuantities[i] <= productionQuantity)
						{
							ClosestIndex = i;
						}
					}
					actionSelected.number = ClosestIndex;
				}
				if (actionSelected.number == 0)
				{
					throw DynaPlex::Error("Somehow ended up selecting a product for which we don't want to produce anything due to inventory threshold");
				}
				actionIndex = actionSelected.number + mdp->nrProducts;
			}

			return actionIndex;
		}

		//MDP and State refer to the specific ones defined in current namespace
		AMBSSuperLitePolicy::AMBSSuperLitePolicy(std::shared_ptr<const MDP> mdp, const DynaPlex::VarGroup& config)
			:mdp{ mdp }
		{
			config.GetOrDefault("backorder_threshold", backorder_threshold, 0.2);
			config.GetOrDefault("inventory_threshold", inventory_threshold, 0.2);
			config.GetOrDefault("setup_threshold", setup_threshold, 2);
		}

		int64_t AMBSSuperLitePolicy::GetAction(const MDP::State& state) const
		{
			MDP::ActionClass actionSelected{};
			int64_t actionIndex = -1;
			// If you're in a product selection state you can choose action Pass or ProductSelection
			if (state.cat.Index() == 0) // 0 = product selection
			{ // if you are still allowed to do a setup, check if any item should be produced due to its expected backorders

				if (state.new_setups.size() < setup_threshold)
				{
					std::vector<int64_t> products_not_produced_yet; // economic order quantity per sku
					std::vector<double> products_below_safety;
					products_below_safety.reserve(mdp->nrProducts);

					// compute economic order quantities and associated costs per product, needed to determine threshold
					// also compute demand distributions to avoid recomputing this at each step
					for (int64_t i = 0; i < mdp->nrProducts; i++) {
						auto& product = state.SKUs[i];

						// determine economic order quantities
						if (product.production_quantity == 0)
						{
							products_not_produced_yet.push_back(i);
							int64_t eoq = static_cast<int64_t>(std::ceil(std::sqrt(2 * product.forecasted_demand * mdp->setupCost / mdp->holdingCost)));

							// determine potential eoq costs
							double safety_stock_level = product.forecasted_demand + backorder_threshold * product.forecasted_deviation;
							if (static_cast<double>(product.inventory_level) >= safety_stock_level)
							{
								products_below_safety.push_back(0.0);
							}
							else
							{
								products_below_safety.push_back((safety_stock_level - static_cast<double>(product.inventory_level)) / product.forecasted_demand);
							}
						}
						else
						{
							products_below_safety.push_back(0.0);
						}
					}

					if (products_not_produced_yet.size() == 0)
					{ // If apparently every product is already produced
						actionSelected.type = MDP::ActionType::Pass;
						actionSelected.number = 0;
						actionIndex = mdp->nrProducts;
					}
					else
					{
						// if there is a product that exceeds the backorder cost threshold, produce it
						if (*std::max_element(products_below_safety.begin(), products_below_safety.end()) > 0.0)
						{
							// find the product with largest gap to threshold
							auto maxElementIterator = std::max_element(products_below_safety.begin(), products_below_safety.end());
							int64_t product_with_largest_gap = std::distance(products_below_safety.begin(), maxElementIterator);

							actionSelected.type = MDP::ActionType::ProductSelection;
							actionSelected.number = product_with_largest_gap;
							actionIndex = product_with_largest_gap;
						}
						else
						{ // if the current product hasn't been produced yet
							auto& product = state.SKUs[state.product_currently_set_up];
							if (product.production_quantity == 0)
							{
								int64_t order_quantity = static_cast<int64_t>(std::ceil(inventory_threshold * std::sqrt(2 * product.forecasted_demand * mdp->setupCost / mdp->holdingCost)));
								int64_t safety_stock_level = static_cast<int64_t>(std::ceil(product.forecasted_demand + backorder_threshold * product.forecasted_deviation));
								int64_t desired_production_quantity = safety_stock_level + order_quantity - (product.inventory_level + product.production_quantity);
								if (desired_production_quantity > 0)
								{
									actionSelected.type = MDP::ActionType::ProductSelection;
									actionSelected.number = state.product_currently_set_up;
									actionIndex = state.product_currently_set_up;
								}
							}

						}
					}
				}

				// nothing new to be produced, go to next period.
				if (actionIndex == -1)
				{
					actionSelected.type = MDP::ActionType::Pass;
					actionSelected.number = 0;
					actionIndex = mdp->nrProducts;
				}
			}
			else // we are in quantity decision state
			{
				actionSelected.type = MDP::ActionType::QuantitySelection;
				actionSelected.number = 0;
				int64_t remainingCapacity = mdp->capacity - state.used_capacity;
				int64_t productionQuantity;
				auto& product = state.SKUs[state.product_currently_set_up];
				int64_t order_quantity = static_cast<int64_t>(std::ceil(inventory_threshold * std::sqrt(2 * product.forecasted_demand * mdp->setupCost / mdp->holdingCost)));
				int64_t safety_stock_level = static_cast<int64_t>(std::ceil(product.forecasted_demand + backorder_threshold * product.forecasted_deviation));
				int64_t desired_production_quantity = std::max(safety_stock_level + order_quantity - product.inventory_level, static_cast<int64_t>(1));
				if (desired_production_quantity > remainingCapacity)
				{
					productionQuantity = remainingCapacity;
				}
				else 
				{
					productionQuantity = desired_production_quantity;
				}
				//actionSelected.number = productionQuantity;
				//std::cout << "Desired production = " << desired_production_quantity << ". Remaining CAP = " << remainingCapacity << ". PQ = " << productionQuantity;
				std::vector<int64_t> actionQuantities(mdp->ActionsList.begin() + mdp->nrProducts + 1, mdp->ActionsList.end());
				// make sure that the production quantity is rounded to the nearest integer that is possible
				if (productionQuantity <= 20)
				{
					actionSelected.number = productionQuantity;
					actionIndex = actionSelected.number + mdp->nrProducts;
				}
				else
				{
					
					int64_t chosenIndex = 19;
					// chose the first index where the quantity >= productionQuantity
					for (int64_t i = 20; i < actionQuantities.size(); i++) {
						if (actionQuantities[i-1] < productionQuantity && actionQuantities[i] >= productionQuantity)
						{
							chosenIndex = i;
							break;
						}
					}
					actionSelected.number = actionQuantities[chosenIndex];
					actionIndex = chosenIndex + mdp->nrProducts + 1;
					//std::cout << ". Chosen Index = " << chosenIndex;
				}
				if (actionSelected.number == 0)
				{
					throw DynaPlex::Error("Somehow ended up selecting a product for which we don't want to produce anything due to inventory threshold");
				}
				
				//actionIndex = actionSelected.number + mdp->nrProducts;
				//std::cout << ". Chosen PQ = " << actionSelected.number  << ". action = " << actionIndex << std::endl;

			}

			return actionIndex;
		}
	}
}