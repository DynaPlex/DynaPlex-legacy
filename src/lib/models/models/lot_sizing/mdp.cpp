#include "mdp.h"
#include "dynaplex/erasure/mdpregistrar.h"
#include "policies.h"
#include <random>
#include <cmath>
#include <set>

namespace DynaPlex::Models {
	namespace lot_sizing /*keep this in line with id below and with namespace name in header*/
	{
		VarGroup MDP::GetStaticInfo() const
		{
			VarGroup vars;		
			int64_t valid_actions = actions.size();
			vars.Add("valid_actions",  valid_actions);
			
			vars.Add("discount_factor", discount_factor);
			vars.Add("horizon_type", "finite");

			//potentially add any stuff that was computed for diagnostics purposes
			//not used by dynaplex framework itself.
			
			return vars;
		}

		bool MDP::IsAllowedAction(const State& state, int64_t action) const {
			// If state category = await product selection, then an action is only allowed if the product has not been produced yet
			if (action > actions.size())
			{
				throw DynaPlex::Error("lot_sizing :: invalid action");
			}
			auto& [type, index] = actions[action];

			auto Current_Decision = state.cat.Index();
			// 0  : product_selection
			// 1  : quantity_selection
			switch (type)
			{
			case ActionType::Pass:
				return Current_Decision == 0;
			case ActionType::ProductSelection:
				//only if we are currently selecting a product, and if the selected product has not been produced before. 
				return Current_Decision == 0 && state.SKUs[index].production_quantity == 0;
			case ActionType::QuantitySelection:
			{
				if (Current_Decision == 0)
					return false;
				if (index == 1)
					return true;
				//if index != 1, then this means that the current action must have a predecessor action. 
				auto& [pred_type, pred_index] = actions[action - 1];
				if (pred_type != ActionType::QuantitySelection)
					throw  DynaPlex::Error("lot_sizing :: logic error in IsAllowedAction");
				auto remaining = capacity - state.used_capacity;
				return pred_index < remaining;
			}
			default:
				throw DynaPlex::Error("lot_sizing :: invalid type in IsAllowedAction");
			}
		}

		double MDP::ModifyStateWithAction(State& state, int64_t action) const
		{

			// costs of setting up  production should be returned
			if (!IsAllowedAction(state, action))
			{				
				DynaPlex::VarGroup state_info = state.ToVarGroup();
				std::cout << state_info.Dump() << std::endl;
				std::cout << "this action (" << action << ") should not be allowed." << std::endl;
				throw DynaPlex::Error("Lot sizing: action not allowed: state.used_capacity");
			}
			auto& [type, index] = actions[action];
			//std::cout << "setup: " << state.product_currently_set_up << " - remaining: " << state.remaining_events << " - action : " << action  << " - used cap: " << state.used_capacity << std::endl;
			switch (type)
			{
			case ActionType::Pass:
				state.cat = StateCategory::AwaitEvent();
				return 0.0;
			case ActionType::ProductSelection:
				if (index == state.product_currently_set_up)
				{ // if it is already set up no setup costs or time are incurred
					state.cat = StateCategory::AwaitAction(1);
					return 0.0;
				}
				else
				{
					state.product_currently_set_up = index;
					for (int64_t i = 0; i < nrProducts; i++)
					{
						auto& product = state.SKUs[i];
						if (product.sku_number == state.product_currently_set_up)
						{
							product.setup_indicator = 1;
						}
						else
						{
							product.setup_indicator = 0;
						}
					}
					state.used_capacity += setupTime;
					state.new_setups.push_back(index);
					state.period_setup_costs += setupCost;
					if (state.used_capacity >= capacity)
						state.cat = StateCategory::AwaitEvent();
					else
						//next is quantity selection:
						state.cat = StateCategory::AwaitAction(1);
					return setupCost;
				}
			case ActionType::QuantitySelection:
			{
				auto remaining = capacity - state.used_capacity;
				if (index < remaining)
				{
					state.SKUs[state.product_currently_set_up].production_quantity = index;
					state.production_plan_AMBS[state.product_currently_set_up] = 0;
					//next up is product selection;
					state.cat = StateCategory::AwaitAction(0);
					state.used_capacity += index;			
				}
				else
				{
					state.SKUs[state.product_currently_set_up].production_quantity = remaining;
					state.production_plan_AMBS[state.product_currently_set_up] = 0;
					state.cat = StateCategory::AwaitEvent();
					state.used_capacity += remaining;
				}
				return 0.0;
			}
			default:
				throw DynaPlex::Error("lot_sizing :: invalid type in IsAllowedAction");
			}

			return 0.0;
		}

		MDP::MDP(const VarGroup& config)
		{
			config.Get("penaltyCost", penaltyCost);
			config.Get("holdingCost", holdingCost);
			config.Get("setupCost", setupCost);
			config.Get("setupTime", setupTime);
			config.Get("capacity", capacity);
			config.Get("nrProducts", nrProducts);
			config.Get("initial_mean", initialForecast);
			config.Get("initial_deviation", initialSigma);
			config.Get("smoothingParameter", smoothingParameter);
			config.Get("inventoryThresholdAMBS", inventoryThresholdAMBS);
			config.Get("backorderThresholdAMBS", backorderThresholdAMBS);
			config.Get("setupThresholdAMBS", setupThresholdAMBS);
			
			config.GetOrDefault("discount_factor", discount_factor, 1.0);
			

			//Creating the list of actions that serves as a lookup table
			for (int64_t i = 0; i < nrProducts; i++)
			{
				actions.push_back({ActionType::ProductSelection,i});
				ActionsList.push_back(i);
			}
			//the pass action:
			actions.push_back({ ActionType::Pass,0 });
			ActionsList.push_back(0);

			// the quantity actions:
			for (int64_t j = 1; j <= capacity;)
			{
				ActionsList.push_back(j);
				actions.push_back({ ActionType::QuantitySelection,j });
				
				if (j < 20) {
					j += 1;
				}
				else if (j < 40) {
					j += 2;
				}
				else if (j < 60) {
					j += 5;
				}
				else if (j < 100) {
					j += 10;
				}
				else if (j < 200) {
					j += 20;
				}
				else {
					j += 100;
				}
			}
			// if the capacity is not included, we add it (e.g. when cap = 25, it will fall out of the loop
			int64_t lastQuantity = ActionsList.back();
			if (lastQuantity != capacity) 
			{
				ActionsList.push_back(capacity);
				actions.push_back({ ActionType::QuantitySelection,capacity });
			}
		}

		MDP::Event MDP::GetEvent(const State& state, RNG& rng) const {
			// For every product, generating the demand based on adans distribution
			std::vector<int64_t> demand_vector;
			for (int product = 0; product < nrProducts; product++) {
				// low volume demand
				//int64_t demand = DynaPlex::DiscreteDist::GetAdanEenigeResingSample(state.SKUs[product].forecasted_demand, state.SKUs[product].forecasted_deviation, rng);
				
				// paper 1 result replication
				int64_t demand = DynaPlex::DiscreteDist::GetUniformSample(state.SKUs[product].forecasted_demand, state.SKUs[product].forecasted_deviation, rng);
				//DynaPlex::DiscreteDist demand_dist = DynaPlex::DiscreteDist::GetAdanEenigeResingDist(state.SKUs[product].forecasted_demand, state.SKUs[product].forecasted_deviation);
				//int64_t demand = demand_dist.GetSample(rng);
				demand_vector.push_back(demand);
			}
			return demand_vector;
		}


		double MDP::ModifyStateWithEvent(State& state,const MDP::Event& event) const
		{
			double reward = 0.0;
			state.period_holding_costs = 0;
			state.period_backorder_costs = 0;
			for (int product_id = 0; product_id < nrProducts; product_id++) {
				// add production and deduct demand
				auto& product = state.SKUs[product_id];
				auto demand = event[product.sku_number];
				product.inventory_level += product.production_quantity - demand;
				
				// reset production state vector for the new period
				product.production_quantity = 0;

				// calculate new demand forecast
				product.forecasted_deviation = sqrt (smoothingParameter * pow(demand - product.forecasted_demand, 2) +
					(1.0 - smoothingParameter) * product.forecasted_deviation * product.forecasted_deviation);

				product.forecasted_demand = smoothingParameter * demand + 
					(1.0 - smoothingParameter) * product.forecasted_demand;

				// calculate reward
				if (product.inventory_level >= 0)
				{
					reward += holdingCost * product.inventory_level;
					state.period_holding_costs += holdingCost * product.inventory_level;
				}
				else
				{
					reward += penaltyCost * (-product.inventory_level);
					state.period_backorder_costs += penaltyCost * (-product.inventory_level);
				}
			}

			// reset used_capacity for the new period

			if (state.used_capacity > capacity)
			{
				state.used_capacity -= capacity;
			}
			else
			{
				state.used_capacity = 0;
			}

			//Next is product selection. 
			state.cat = StateCategory::AwaitAction(0);

			//Uncomment below statements when you are doing AMBS simulation
			//std::tuple<std::vector<int64_t>, int64_t> AMBSPlan = DetermineAMBSProductionPlan(state);
			//state.production_plan_AMBS = std::get<0>(AMBSPlan);
			//state.last_product_AMBS = std::get<1>(AMBSPlan);
			
			
			// One less event remaining, and starting again with an empty setup list
			state.remaining_events -= 1;
			state.new_setups.clear();
			state.period_setup_costs = 0;

			if (state.remaining_events == 0)
			{
				state.cat = StateCategory::Final();
			}
			return reward;
		}

		void MDP::GetFeatures(const State& state, DynaPlex::Features& features) const {
			// the variant where we put currently set up product on top
			
			auto& prod_ready = state.SKUs[state.product_currently_set_up];
			if (prod_ready.sku_number != state.product_currently_set_up)
				throw DynaPlex::Error("lot_sizing : GetFeatures - issue in logic");
			prod_ready.AddSKUToFeatures(features);
			
			for (size_t i = 0; i < state.SKUs.size(); i++)
			{//Add all features again. 
				state.SKUs[i].AddSKUToFeatures(features);
			}

			features.Add(state.used_capacity);
			//features.Add(state.remaining_events);
		}
		
		DynaPlex::StateCategory MDP::GetStateCategory(const State& state) const
		{
			return state.cat;
		}

		MDP::State MDP::GetInitialState() const
		{
			State state{};
			state.SKUs = std::vector<SKU>{};
			state.SKUs.reserve(nrProducts);

			for (size_t i = 0; i < nrProducts; i++)
			{
				SKU item{};
				item.sku_number = i;
				item.forecasted_demand = initialForecast;
				item.forecasted_deviation = initialSigma;
				item.production_quantity = 0;
				item.inventory_level = std::ceil(initialForecast + 1.282 * initialSigma); // base stock 90%
				state.SKUs.push_back(item);
			}
			//we start with selecting a product to produce
			state.cat = StateCategory::AwaitAction(0);
			state.product_currently_set_up = 0;
			for (int64_t i = 0; i < nrProducts; i++)
			{
				auto& product = state.SKUs[i];
				if (product.sku_number == state.product_currently_set_up)
				{
					product.setup_indicator = 1;
				}
				else
				{
					product.setup_indicator = 0;
				}
			}
			state.used_capacity = 0;

			// initialized to zero
			for (size_t i = 0; i < nrProducts; i++)
			{
				state.production_plan_AMBS.push_back(0);
			}
			state.last_product_AMBS = 0;
			
			// uncomment on if you run AMBS heuristic
			//std::tuple<std::vector<int64_t>, int64_t> AMBSPlan = DetermineAMBSProductionPlan(state);
			//state.production_plan_AMBS = std::get<0>(AMBSPlan);
			//state.last_product_AMBS = std::get<1>(AMBSPlan);
			
			state.remaining_events = 100;
			
			return state;
		}

		std::tuple<std::vector<int64_t>, int64_t> MDP::DetermineAMBSProductionPlan(State& state) const
		{
			int64_t planned_capacity = state.used_capacity; // setup based on potential setup carryover time
			std::vector<int64_t> planned_production = std::vector<int64_t>(nrProducts, 0); 
			std::vector<int64_t> new_setup_skus; // list of SKUs that have to be set up
			std::vector<int64_t> eoq_skus; // economic order quantity per sku
			std::vector<double> eoq_costs_skus; // theoretical costs of eoq policy per sku (if no stochasticity)
			std::vector<DynaPlex::DiscreteDist> demand_distributions; // demand distribution per product
			bool last_product_determined = false; // indicator if we have determined what is the last product
			int64_t last_product_scheduled; // indicator which product is the last
			bool stop_production = false; // bool used to say if we should stop production
			bool inventory_max = false; // bool used to indicate if we have reached max production

			// compute economic order quantities and associated costs per product, needed to determine threshold
			// also compute demand distributions to avoid recomputing this at each step
			for (int64_t i = 0; i < nrProducts; i++) {
				auto& product = state.SKUs[i];

				// determine economic order quantities
				int64_t eoq = static_cast<int64_t>(std::ceil(std::sqrt(2 * product.forecasted_demand * setupCost / holdingCost)));
				eoq_skus.push_back(eoq);

				// determine potential eoq costs
				double eoq_costs = setupCost * product.forecasted_demand / eoq + holdingCost * eoq / 2;
				eoq_costs_skus.push_back(eoq_costs);

				// determine demand distributions, determine Uniform or AER!! (paper 1 replication)
				DynaPlex::DiscreteDist sku_demand_dist = DynaPlex::DiscreteDist::GetUniformDist(product.forecasted_demand,
					product.forecasted_deviation);
				demand_distributions.push_back(sku_demand_dist);
			}

			while (planned_capacity < capacity)
			{
				// compute expected backorder costs per product
				std::vector<double> ebo_sku;
				ebo_sku.reserve(nrProducts);
				std::vector<double> ebo_exceeded_sku;
				ebo_exceeded_sku.reserve(nrProducts);

				for (int64_t i = 0; i < nrProducts; i++) {
					auto& product = state.SKUs[i];
					double expected_backorders = 0.0;
					if (std::find(new_setup_skus.begin(), new_setup_skus.end(), i) != new_setup_skus.end())
					{ // if it is already set up, we can produce more of it
						auto& sku_demand_dist = demand_distributions[i];
						expected_backorders = CalculateExpectedBacklogCosts(product.inventory_level + planned_production[i], sku_demand_dist.QuantityProbabilities());
					}
					else if (i == state.product_currently_set_up)
					{ // product is set up in the beginning
						auto& sku_demand_dist = demand_distributions[i];
						expected_backorders = CalculateExpectedBacklogCosts(product.inventory_level + planned_production[i], sku_demand_dist.QuantityProbabilities());
					}
					else if (new_setup_skus.size() < setupThresholdAMBS)
					{ // still allowed to set up a new product
						auto& sku_demand_dist = demand_distributions[i];
						expected_backorders = CalculateExpectedBacklogCosts(product.inventory_level + planned_production[i],
							sku_demand_dist.QuantityProbabilities());
					}
					ebo_sku.push_back(expected_backorders);
					double backorders_exceeding_threshold = std::max(expected_backorders - backorderThresholdAMBS * eoq_costs_skus[i], 0.0);
					ebo_exceeded_sku.push_back(backorders_exceeding_threshold);
				}
				
				// if there is a product that exceeds the backorder cost threshold, produce it
				if (*std::max_element(ebo_exceeded_sku.begin(), ebo_exceeded_sku.end()) > 0.0)
				{
					// find the product with largest gap to threshold
					auto maxElementIterator = std::max_element(ebo_exceeded_sku.begin(), ebo_exceeded_sku.end());
					int64_t product_with_largest_gap = std::distance(ebo_exceeded_sku.begin(), maxElementIterator);

					if (std::find(new_setup_skus.begin(), new_setup_skus.end(), product_with_largest_gap) == new_setup_skus.end()
						&& product_with_largest_gap != state.product_currently_set_up)
					{ // perform a setup if needed
						new_setup_skus.push_back(product_with_largest_gap);
						planned_capacity += setupTime;
						if (planned_capacity >= capacity)
						{ // if setup can only be started, this will be the last product
							last_product_determined = true;
							last_product_scheduled = product_with_largest_gap;
						}
					}
					if (planned_capacity < capacity)
					{ // produce the item if there is still capacity remaining after the setup
						planned_production[product_with_largest_gap] += 1;
						planned_capacity += 1;
					}
				}
				else 
				{ // There are no products that exceed the backorder threshold. We will sensibly produce what is set up in this period
					// list of produced skus
					std::vector<int64_t> produced_skus;
					produced_skus.push_back(state.product_currently_set_up);
					produced_skus.insert(produced_skus.end(), new_setup_skus.begin(), new_setup_skus.end());

					if (produced_skus.size() != std::set<int64_t>(produced_skus.begin(), produced_skus.end()).size())
					{
						throw DynaPlex::Error("Somehow current setup ended up in new setups list");
					}

					if (produced_skus.size() <= 2)
					{ // produce the only sku up to the max for inventory;
						last_product_determined = true;
						if (produced_skus.size() == 1)
						{
							last_product_scheduled = produced_skus[0]; // the old setup is produced last
						}
						else // 2 products produced, 1 old and 1 new setup
						{
							last_product_scheduled = produced_skus[1]; // the new setup is produced last
						}

						// in any case, the currently set up product is produced first to maximum inventory
						auto& product = state.SKUs[produced_skus[0]];
						bool inventory_max = false;
						while (inventory_max == false && planned_capacity < capacity)
						{
							if (product.inventory_level + planned_production[produced_skus[0]] + 1 < inventoryThresholdAMBS * eoq_skus[produced_skus[0]])
							{ // still allowed given inventory
								planned_production[produced_skus[0]] += 1;
								planned_capacity += 1;
							}
							else
							{ // reached inventory max
								inventory_max = true;
							}
						}
					}
					else // more than 2 produced skus
					{
						// determine additional products list and calculate inventory ratios for newly set up products
						std::vector<double> inventory_ratios_for_last;
						for (const auto& sku : new_setup_skus) {
							auto& product = state.SKUs[sku];
							double inventory_ratio = static_cast<double>((planned_production[sku] + product.inventory_level)) / static_cast<double>(eoq_skus[sku]);
							inventory_ratios_for_last.push_back(inventory_ratio);

						}

						// determine last product based on minimum inventory
						auto minElementIterator = std::min_element(inventory_ratios_for_last.begin(), inventory_ratios_for_last.end());
						int minInventoryRatioIndex = std::distance(inventory_ratios_for_last.begin(), minElementIterator);
						last_product_determined = true;
						last_product_scheduled = new_setup_skus[minInventoryRatioIndex];

						// remove this last_product from the produced_skus list 
						auto removeProductIterator = std::find(produced_skus.begin(), produced_skus.end(), last_product_scheduled);
						produced_skus.erase(removeProductIterator);

						// recompute inventory ratios, but now for all produced_skus (except last)
						std::vector<double> inventory_ratios;
						for (const auto& sku : produced_skus) {
							auto& product = state.SKUs[sku];
							double inventory_ratio = static_cast<double>((planned_production[sku] + product.inventory_level)) / static_cast<double>(eoq_skus[sku]);
							inventory_ratios.push_back(inventory_ratio);
						}

						while (planned_capacity < capacity && produced_skus.size() > 0)
						{ // loop to go through the list of skus
							auto minElementIterator = std::min_element(inventory_ratios.begin(), inventory_ratios.end());
							int minInventoryRatioIndex = std::distance(inventory_ratios.begin(), minElementIterator);
							auto& product = state.SKUs[produced_skus[minInventoryRatioIndex]];
							if (product.inventory_level + planned_production[produced_skus[minInventoryRatioIndex]] + 1 < inventoryThresholdAMBS * eoq_skus[produced_skus[minInventoryRatioIndex]])
							{ // still allowed given inventory
								planned_production[produced_skus[minInventoryRatioIndex]] += 1;
								planned_capacity += 1;
							}
							else
							{ // reached inventory max
								auto removeProductIterator = std::find(produced_skus.begin(), produced_skus.end(), produced_skus[minInventoryRatioIndex]);
								produced_skus.erase(removeProductIterator);
								inventory_ratios.erase(minElementIterator);
							}
						}
					}
					while (planned_capacity < capacity && last_product_determined)
					{ // produce last product up to inventory if there is still capacity left
						auto& product = state.SKUs[last_product_scheduled];
						if (product.inventory_level + planned_production[last_product_scheduled] + 1 < inventoryThresholdAMBS * eoq_skus[last_product_scheduled])
						{ // still allowed given inventory
							planned_production[last_product_scheduled] += 1;
							planned_capacity += 1;
						}
						else
						{ // reached inventory max
							planned_capacity = capacity;
						}
					}
				}
			}
			if (last_product_determined == false)
			{ // determine last_product based on new setups if capacity runs out
				if (new_setup_skus.size() == 0)
				{
					last_product_determined = true;
					last_product_scheduled = state.product_currently_set_up;
				}
				else
				{
					std::vector<double> inventory_ratios;

					for (const auto& sku : new_setup_skus) {
						auto& product = state.SKUs[sku];
						double inventory_ratio = (planned_production[sku] + product.inventory_level) / eoq_skus[sku];
						inventory_ratios.push_back(inventory_ratio);
					}

					auto minElementIterator = std::min_element(inventory_ratios.begin(), inventory_ratios.end());
					int minInventoryRatioIndex = std::distance(inventory_ratios.begin(), minElementIterator);
					last_product_determined = true;
					last_product_scheduled = new_setup_skus[minInventoryRatioIndex];
				}

			}
			return std::make_tuple(planned_production, last_product_scheduled);
		}

		double MDP::CalculateExpectedBacklogCosts(int64_t inventory, std::vector<DiscreteDist::QtyProb> pmf) const
		{
			double expected_backorders = 0.0;
			for (const auto& tuple : pmf) {
				int64_t d = std::get<0>(tuple);
				double probability = std::get<1>(tuple);
				expected_backorders += probability * static_cast<double>(std::max(static_cast<int>(d - inventory), 0));
			}
			return expected_backorders;
		}

		MDP::State MDP::GetState(const DynaPlex::VarGroup& vars) const
		{
			State state{};
			vars.Get("cat", state.cat);
			vars.Get("product_currently_set_up", state.product_currently_set_up);
			vars.Get("used_capacity", state.used_capacity);
			vars.Get("SKUs", state.SKUs);
			vars.Get("last_product_AMBS", state.last_product_AMBS);
			vars.Get("production_plan_AMBS", state.production_plan_AMBS);
			vars.Get("remaining_events", state.remaining_events);
			return state;
		}

		DynaPlex::VarGroup MDP::State::ToVarGroup() const
		{
			DynaPlex::VarGroup vars;
			vars.Add("cat", cat);
			vars.Add("product_currently_set_up", product_currently_set_up);
			vars.Add("used_capacity", used_capacity);
			vars.Add("SKUs", SKUs);
			vars.Add("last_product_AMBS", last_product_AMBS);
			vars.Add("production_plan_AMBS", production_plan_AMBS);
			vars.Add("remaining_events", remaining_events);
			return vars;
		}

		void MDP::RegisterPolicies(DynaPlex::Erasure::PolicyRegistry<MDP>& registry) const
		{
			registry.Register<AMBSPolicy>("ambs",
				"The heuristic rule used in Van Hezewijk, Dellaert, Van Woensel and Gademann (2023), cannot be used as rollout");
			registry.Register<AMBSLitePolicy>("ambslite",
				"The heuristic rule that is a bit less complicated than the one used in Van Hezewijk, Dellaert, Van Woensel and Gademann (2023) and can be used as rollout.");
			registry.Register<AMBSSuperLitePolicy>("ambssuperlite",
				"An even lighter policy than the AMBS lite so that it can be used as fast rollout policy");
		}

		void Register(DynaPlex::Registry& registry)
		{
			DynaPlex::Erasure::MDPRegistrar<MDP>::RegisterModel(
				/*=id though which the MDP will be retrievable*/ "lot_sizing",
				/*description*/ "Lot sizing problem, see e.g. Van Hezewijk (2023) for a formal description. (parameters: p, h, k, nr of products, capacity, demand_dist.)",
				/*reference to passed registry*/registry); 
		}
	}
}

