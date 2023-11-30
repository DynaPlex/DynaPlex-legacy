#include "policies.h"
#include "mdp.h"
#include "dynaplex/error.h"
#include <algorithm>
namespace DynaPlex::Models {
	namespace lot_sizing /*keep this namespace name in line with the name space in which the mdp corresponding to this policy is defined*/
	{

		//MDP and State refer to the specific ones defined in current namespace
		AMBSPolicy::AMBSPolicy(std::shared_ptr<const MDP> mdp, const VarGroup& config)
			:mdp{ mdp }
		{
			//Here, you may initiate any policy parameters.
			config.GetOrDefault("backorder_threshold", backorder_threshold, 1.0);
			config.GetOrDefault("inventory_threshold", inventory_threshold, 1.0);
			config.GetOrDefault("setup_threshold", setup_threshold, 1);
			period_planned = false;

			
		}

		std::tuple<std::vector<int64_t>, int64_t> AMBSPolicy::PlanProduction(const MDP::State& state)
		{
			int64_t planned_capacity = 0;
			std::vector<int64_t> planned_production = std::vector<int64_t>(mdp->nrProducts, 0);
			std::vector<int64_t> new_setup_skus; // list of SKUs that have to be set up
			std::vector<int64_t> eoq_skus; // economic order quantity per sku
			std::vector<double> eoq_costs_skus; // theoretical costs of eoq policy per sku (if no stochasticity)
			std::vector<DynaPlex::DiscreteDist> demand_distributions; // demand distribution per product
			bool last_product_determined = false;
			int64_t last_product_scheduled;

			// compute economic order quantities and associated costs per product, needed to determine threshold
			// also compute demand distributions to avoid recomputing this at each step
			for (int i = 0; i < mdp->nrProducts; i++) {
				auto& product = state.SKUs[i];
				int64_t eoq = static_cast<int64_t>(std::ceil(std::sqrt(2 * product.forecasted_demand * mdp->setupCost / mdp->holdingCost)));
				eoq_skus.push_back(eoq);
				double eoq_costs = mdp->setupCost * product.forecasted_demand / eoq + mdp->holdingCost * eoq / 2;
				eoq_costs_skus.push_back(eoq_costs);
				DynaPlex::DiscreteDist sku_demand_dist = DynaPlex::DiscreteDist::GetAdanEenigeResingDist(product.forecasted_demand,
					product.forecasted_deviation);
				demand_distributions.push_back(sku_demand_dist);
			}

			while (planned_capacity < mdp->capacity)
			{
				// compute expected backorder costs per product
				std::vector<double> expected_backorders_per_sku;
				std::vector<double> backorders_exceeding_threshold_per_sku;
				for (int64_t i = 0; i < mdp->nrProducts; i++) {
					auto& product = state.SKUs[i];
					double expected_backorders = 0.0;
					if (new_setup_skus.size() < setup_threshold // still allowed to add products
						or i == state.product_currently_set_up // product is already set up in beginning
						or (std::find(new_setup_skus.begin(), new_setup_skus.end(), i) != new_setup_skus.end())) // product already set up in period
					{ 
						auto& sku_demand_dist = demand_distributions[i];
						expected_backorders = AMBSPolicy::CalculateExpectedBacklogCosts(product.inventory_level + planned_production[i],
							sku_demand_dist.QuantityProbabilities());
						
					}
					expected_backorders_per_sku.push_back(expected_backorders);
					double backorders_exceeding_threshold = std::max(expected_backorders - backorder_threshold * eoq_costs_skus[i], 0.0);
					backorders_exceeding_threshold_per_sku.push_back(backorders_exceeding_threshold);

				}

				// if there is a product that exceeds the backorder cost threshold, produce it
				if (*std::max_element(backorders_exceeding_threshold_per_sku.begin(), backorders_exceeding_threshold_per_sku.end()) > 0.0)
				{
					auto maxElementIterator = std::max_element(backorders_exceeding_threshold_per_sku.begin(), backorders_exceeding_threshold_per_sku.end());
					int64_t product_with_largest_gap = std::distance(backorders_exceeding_threshold_per_sku.begin(), maxElementIterator);
					if (std::find(new_setup_skus.begin(), new_setup_skus.end(), product_with_largest_gap) == new_setup_skus.end()
						and product_with_largest_gap != state.product_currently_set_up)
					{
						new_setup_skus.push_back(product_with_largest_gap);
						if (planned_capacity + mdp->setupTime >= mdp->capacity)
						{
							last_product_determined = true;
							last_product_scheduled = product_with_largest_gap;
						}
						planned_capacity += mdp->setupTime; // could exit the while loop and go to determine last product
					}
					planned_production[product_with_largest_gap] += 1;
					planned_capacity += 1;
				}
				else // else produce the products set up in this period if it doesn't exceed the remaining capacity yet
				{
					bool stop_production = false;

					// list of produced skus
					std::vector<int64_t> produced_skus; 
					produced_skus.push_back(state.product_currently_set_up);
					produced_skus.insert(produced_skus.end(), new_setup_skus.begin(), new_setup_skus.end());

					if (produced_skus.size() == 1)
					{ // produce the only sku up to the max for inventory;
						while (stop_production == false)
						{
							last_product_determined = true;
							last_product_scheduled = produced_skus[0];
							auto& product = state.SKUs[produced_skus[0]];
							if (product.inventory_level + planned_production[produced_skus[0]] + 1 < inventory_threshold * eoq_skus[produced_skus[0]])
							{ // still allowed given inventory
								planned_production[produced_skus[0]] += 1;
								planned_capacity += 1;
							}
							else
							{ // reached inventory max
								stop_production == true;
							}
						}
					}
					else
					{
						// determine additional products list and calculate inventory ratios
						std::vector<double> inventory_ratios;

						for (const auto& sku : produced_skus) {
							auto& product = state.SKUs[sku];
							double inventory_ratio = (planned_production[sku] + product.inventory_level) / eoq_skus[sku];
							inventory_ratios.push_back(inventory_ratio);
						}

						// determine last product based on minimum inventory
						auto minElementIterator = std::min_element(inventory_ratios.begin(), inventory_ratios.end());
						int minInventoryRatioIndex = std::distance(inventory_ratios.begin(), minElementIterator);
						last_product_determined = true;
						last_product_scheduled = produced_skus[minInventoryRatioIndex];

						// remove this last_product from the produced_skus list & inventory ratios
						auto removeProductIterator = std::find(produced_skus.begin(), produced_skus.end(), last_product_scheduled);
						produced_skus.erase(removeProductIterator);
						inventory_ratios.erase(minElementIterator);

						while (stop_production == false)
						{ // loop to go through the list of skus
							auto minElementIterator = std::min_element(inventory_ratios.begin(), inventory_ratios.end());
							int minInventoryRatioIndex = std::distance(inventory_ratios.begin(), minElementIterator);
							auto& product = state.SKUs[produced_skus[minInventoryRatioIndex]];
							if (product.inventory_level + planned_production[produced_skus[minInventoryRatioIndex]] + 1 < inventory_threshold * eoq_skus[produced_skus[minInventoryRatioIndex]])
							{ // still allowed given inventory
								planned_production[produced_skus[minInventoryRatioIndex]] += 1;
								planned_capacity += 1;
							}
							else
							{ // reached inventory max
								auto removeProductIterator = std::find(produced_skus.begin(), produced_skus.end(), produced_skus[minInventoryRatioIndex]);
								produced_skus.erase(removeProductIterator);
								inventory_ratios.erase(minElementIterator);
								if (produced_skus.size() == 0)
								{
									stop_production == true;
								}
							}
						}
					}
					
					if (!last_product_determined)
					{ // determine last_product based on new setups if capacity runs out
						std::vector<double> inventory_ratios;

						for (const auto& sku : new_setup_skus) {
							auto& product = state.SKUs[sku];
							double inventory_ratio = (planned_production[sku] + product.inventory_level) / eoq_skus[sku];
							inventory_ratios.push_back(inventory_ratio);
						}

						auto minElementIterator = std::min_element(inventory_ratios.begin(), inventory_ratios.end());
						int minInventoryRatioIndex = std::distance(inventory_ratios.begin(), minElementIterator);
						last_product_determined = true;
						last_product_scheduled = produced_skus[minInventoryRatioIndex];
					}
				}
			}
			period_planned = true;
			return std::make_tuple(planned_production, last_product_scheduled);

		}

		int64_t GetAction(const MDP::State& state) 
		{
			if (!period_planned)
			{
				planning_outcome = AMBSPolicy::PlanProduction(state);
			}
			return 0;
		}

		double AMBSPolicy::CalculateExpectedBacklogCosts(int64_t inventory, std::vector<DiscreteDist::QtyProb> pmf) const
		{
			double expected_backorders = 0.0;
			for (const auto& tuple: pmf) {
				int64_t d = std::get<0>(tuple);
				double probability = std::get<1>(tuple);
				expected_backorders += probability * static_cast<double>(std::max(static_cast<int>(d - inventory), 0));
			}
			return expected_backorders;
		}
	}
}