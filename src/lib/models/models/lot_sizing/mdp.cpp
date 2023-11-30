#include "mdp.h"
#include "dynaplex/erasure/mdpregistrar.h"
#include "policies.h"

namespace DynaPlex::Models {
	namespace lot_sizing /*keep this in line with id below and with namespace name in header*/
	{
		VarGroup MDP::GetStaticInfo() const
		{
			VarGroup vars;		
			int64_t valid_actions = actions.size();
			vars.Add("valid_actions",  valid_actions);
			
			vars.Add("discount_factor", discount_factor);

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
				throw DynaPlex::Error("Lot sizing: action not allowed: state.used_capacity: " + std::to_string(state.used_capacity) + 
					"  available capacity: " + std::to_string(capacity) + "  state.product_currently_set_up: " + std::to_string(state.product_currently_set_up) +
					"  action: " + std::to_string(action));
			}
			auto& [type, index] = actions[action];

			switch (type)
			{
			case ActionType::Pass:
				state.cat = StateCategory::AwaitEvent();
				return 0.0;
			case ActionType::ProductSelection:
				state.product_currently_set_up = index;
				state.used_capacity += setupTime;
				if (state.used_capacity >= capacity)
					state.cat = StateCategory::AwaitEvent();
				else
					//next is quantity selection:
					state.cat = StateCategory::AwaitAction(1);
				return setupCost;
			case ActionType::QuantitySelection:
			{
				auto remaining = capacity - state.used_capacity;
				if (index < remaining)
				{
					state.SKUs[state.product_currently_set_up].production_quantity = index;
					//next up is product selection;
					state.cat = StateCategory::AwaitAction(0);
					state.used_capacity += index;			
				}
				else
				{
					state.SKUs[state.product_currently_set_up].production_quantity = remaining;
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
			for (int i = 0; i < nrProducts; i++)
			{
				actions.push_back({ActionType::ProductSelection,i});
				ActionsList.push_back(i);
			}
			//the pass action:
			actions.push_back({ ActionType::Pass,0 });

			for (int j = 1; j <= capacity; )
			{
				ActionsList.push_back(j);
				actions.push_back({ ActionType::QuantitySelection,j });
				if (j < 20) {
					j += 1;
				}
				else if (j < 30) {
					j += 2;
				}
				else if (j < 50) {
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


		}


		MDP::Event MDP::GetEvent(const State& state, RNG& rng) const {
			// For every product, generating the demand based on adans distribution
			std::vector<int64_t> demand_vector;
			for (int product = 0; product < nrProducts; product++) {		
			
				
				//	DynaPlex::DiscreteDist demand_dist = DynaPlex::DiscreteDist::GetAdanDist(state.SKUs[product].forecasted_demand, state.SKUs[product].forecasted_deviation);
				
				DynaPlex::DiscreteDist demand_dist = DynaPlex::DiscreteDist::GetPoissonDist(state.SKUs[product].forecasted_demand);
				int64_t demand = demand_dist.GetSample(rng);
				demand_vector.push_back(demand);
			}
			return demand_vector;
		}


		double MDP::ModifyStateWithEvent(State& state,const MDP::Event& event) const
		{
			double reward = 0.0;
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
				}
				else
				{
					reward += penaltyCost * (-product.inventory_level);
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
			return reward;
		}

		void MDP::GetFeatures(const State& state, DynaPlex::Features& features) const {
			auto& prod_ready = state.SKUs[state.product_currently_set_up];
			if (prod_ready.sku_number != state.product_currently_set_up)
				throw DynaPlex::Error("lot_sizing : GetFeatures - issue in logic");
			prod_ready.AddSKUToFeatures(features);
		
			for (size_t i = 0; i < state.SKUs.size(); i++)
			{//Add all features again. 
				state.SKUs[i].AddSKUToFeatures(features);
			}

			features.Add(state.used_capacity);
			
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
				item.inventory_level = initialForecast;
				state.SKUs.push_back(item);
			}
			//we start with selecting a product to produce
			state.cat = StateCategory::AwaitAction(0);
			state.product_currently_set_up = 0;
			state.used_capacity = 0;
			std::tuple<std::vector<int64_t>, int64_t> AMBSPlan = DetermineAMBSProductionPlan(state);
			state.production_plan_AMBS = std::get<0>(AMBSPlan);
			state.last_product_AMBS = std::get<1>(AMBSPlan);
			
			return state;
		}



		
		MDP::State MDP::GetState(const DynaPlex::VarGroup& vars) const
		{
			State state{};
			vars.Get("cat", state.cat);
			vars.Get("product_currently_set_up", state.product_currently_set_up);
			vars.Get("used_capacity", state.used_capacity);
			vars.Get("SKUs", state.SKUs);
			return state;
		}
		DynaPlex::VarGroup MDP::State::ToVarGroup() const
		{
			DynaPlex::VarGroup vars;
			vars.Add("cat", cat);
			vars.Add("product_currently_set_up", product_currently_set_up);
			vars.Add("used_capacity", used_capacity);
			vars.Add("SKUs", SKUs);
			return vars;
		}

		void MDP::RegisterPolicies(DynaPlex::Erasure::PolicyRegistry<MDP>& registry) const
		{
			registry.Register<AMBSPolicy>("ambs",
				"The heuristic rule used in Van Hezewijk, Dellaert, Van Woensel and Gademann (2023)");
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

