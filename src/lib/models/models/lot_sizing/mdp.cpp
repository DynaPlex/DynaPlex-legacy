#include "mdp.h"
#include "dynaplex/erasure/mdpregistrar.h"

namespace DynaPlex::Models {
	namespace lot_sizing /*keep this in line with id below and with namespace name in header*/
	{
		std::vector<int64_t> MDP::ActionsList;
		VarGroup MDP::GetStaticInfo() const
		{
			VarGroup vars;		
			vars.Add("valid_actions", nrProducts * (capacity * 1));
			
			vars.Add("discount_factor", discount_factor);

			//potentially add any stuff that was computed for diagnostics purposes
			//not used by dynaplex framework itself.
			
			return vars;
		}

		double MDP::ModifyStateWithAction(State& state, int64_t action) const
		{
			// costs of setting up  production should be returned
			if (!IsAllowedAction(state, action))
			{				
				throw DynaPlex::Error("Lot sizing: action not allowed: state.used_capacity: " + std::to_string(state.used_capacity) + 
					"  available capacity: " + std::to_string(capacity) + "  state.product_ready: " + std::to_string(state.product_ready) +
					"  action: " + std::to_string(action));
			}
			state.cat = StateCategory::AwaitEvent();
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
			
			//providing discount_factor is optional. 
			if (config.HasKey("discount_factor"))
				config.Get("discount_factor", discount_factor);
			else
				discount_factor = 1.0;

			//Creating the list of actions that serves as a lookup table
			for (int i = 0; i <= nrProducts; i++)
			{
				ActionsList.push_back(i);
			}
			for (int j = 1; j <= capacity; )
			{
				ActionsList.push_back(j);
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
				DynaPlex::VarGroup demandVars;
				demandVars.Add("type", "adan");
				demandVars.Add("mean", state.forecasted_demand[product]);
				demandVars.Add("stdev", state.forecasted_deviation[product]);
				DynaPlex::DiscreteDist demand_dist = DynaPlex::DiscreteDist(demandVars);
				int64_t demand = demand_dist.GetSample(rng);
				demand_vector.push_back(demand);
			}
			return demand_vector;
		}


		double MDP::ModifyStateWithEvent(State& state,const MDP::Event& event) const
		{
			state.cat = StateCategory::AwaitAction();
			double reward = 0.0;
			for (int product = 0; product < nrProducts; product++) {
				// add production and deduct demand
				state.inventory_level[product] += state.production_quantity[product] - event[product];
				
				// reset production state vector for the new period
				state.production_quantity[product] = 0;

				// calculate new demand forecast
				state.forecasted_deviation[product] = sqrt(smoothingParameter * pow(event[product] - state.forecasted_demand[product], 2) +
					(1.0 - smoothingParameter) * pow(state.forecasted_deviation[product], 2));
				state.forecasted_demand[product] = smoothingParameter * event[product] + 
					(1.0 - smoothingParameter) * state.forecasted_demand[product];

				// calculate reward
				if (state.inventory_level[product] >= 0)
				{
					reward += holdingCost * state.inventory_level[product];
				}
				else
				{
					reward += penaltyCost * (-state.inventory_level[product]);
				}
			}

			// reset used_capacity for the new period
			state.used_capacity = 0;

			return reward;
		}

		void MDP::GetFeatures(const State& state, DynaPlex::Features& features) const {
			features.Add(state.inventory_level);
			features.Add(state.forecasted_demand);
			features.Add(state.forecasted_deviation);
			features.Add(state.product_ready);
			features.Add(state.used_capacity);
			features.Add(state.production_quantity);
		}
		
		DynaPlex::StateCategory MDP::GetStateCategory(const State& state) const
		{
			return state.cat;
		}

		bool MDP::IsAllowedAction(const State& state, int64_t action) const {
			// If state category = await product selection, then an action is only allowed if the product has not been produced yet
			if (GetStateCategory(state) == StateCategory::AwaitAction()) {
				if (state.production_quantity[action] == 0) {
					return true;
				}
				else {
					return false;
				}
			}

			// to do: If state category = await quantity decision, then an action is only allowed if it fits in the remaining capacity
			// if not multiple state categories look at implementation in old dynaplex
		}

		MDP::State MDP::GetInitialState() const
		{
			auto inventory = std::vector<int64_t>{};
			inventory.reserve(nrProducts);

			auto forecast_demand = std::vector<double>{};
			forecast_demand.reserve(nrProducts);

			auto forecast_sigma = std::vector<double>{};
			forecast_sigma.reserve(nrProducts);

			auto production = std::vector<int64_t>{};
			production.reserve(nrProducts);
			
			for (size_t i = 0; i < nrProducts; i++)
			{
				inventory.push_back(0); 
				forecast_demand.push_back(initialForecast);
				forecast_sigma.push_back(initialSigma);
				production.push_back(0);
			}
			State state{};
			state.cat = StateCategory::AwaitAction();
			state.inventory_level = inventory;
			state.forecasted_demand = forecast_demand;
			state.forecasted_deviation = forecast_sigma;
			state.product_ready = 0;
			state.used_capacity = 0;
			state.production_quantity = production;

			return state;
		}

		
		MDP::State MDP::GetState(const DynaPlex::VarGroup& vars) const
		{
			State state{};
			vars.Get("cat", state.cat);
			vars.Get("inventory_level", state.inventory_level);
			vars.Get("forecasted_demand", state.forecasted_demand);
			vars.Get("forecasted_deviation", state.forecasted_deviation);
			vars.Get("product_ready", state.product_ready);
			vars.Get("used_capacity", state.used_capacity);
			vars.Get("production_quantity", state.production_quantity);
			return state;
		}
		DynaPlex::VarGroup MDP::State::ToVarGroup() const
		{
			DynaPlex::VarGroup vars;
			vars.Add("cat", cat);
			vars.Add("inventory_level", inventory_level);
			vars.Add("forecasted_demand", forecasted_demand);
			vars.Add("forecasted_deviation", forecasted_deviation);
			vars.Add("product_ready", product_ready);
			vars.Add("used_capacity", used_capacity);
			vars.Add("production_quantity", production_quantity);
			return vars;
		}


		void Register(DynaPlex::Registry& registry)
		{
			DynaPlex::Erasure::MDPRegistrar<MDP>::RegisterModel(
				/*=id though which the MDP will be retrievable*/ "lot_sizing",
				/*description*/ "Lot sizing problem, see e.g. Van Hezewijk (2022) for a formal description. (parameters: p, h, k, nr of products, capacity, demand_dist.)",
				/*reference to passed registry*/registry); 
		}
	}
}

