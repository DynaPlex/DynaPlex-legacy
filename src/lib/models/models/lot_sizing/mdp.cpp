#include "mdp.h"
#include "dynaplex/erasure/mdpregistrar.h"

namespace DynaPlex::Models {
	namespace lot_sizing /*keep this in line with id below and with namespace name in header*/
	{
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
			if (!IsAllowedAction(state, action))
			{				
				throw DynaPlex::Error("Lot sizing: action not allowed: state.used_capacity: " + std::to_string(state.used_capacity) + 
					"  available capacity: " + std::to_string(capacity) + "  state.product_ready: " + std::to_string(state.product_ready) +
					"  action: " + std::to_string(action));
			}
			state.state_vector.push_back(action);
			state.total_inv += action;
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
			config.Get("demand_dist",demand_dist);
			
			//providing discount_factor is optional. 
			if (config.HasKey("discount_factor"))
				config.Get("discount_factor", discount_factor);
			else
				discount_factor = 1.0;
			
		}


		MDP::Event MDP::GetEvent(const State& state, RNG& rng) const {
			// hier moet ik dus opnieuw de demand_dist gaan genereren, met nieuwe mean en stdev die uit de state space komen.
			return demand_dist.GetSample(rng);
		}


		std::vector<std::tuple<MDP::Event, double>> MDP::EventProbabilities() const {
			return demand_dist.QuantityProbabilities();
		}

		double MDP::ModifyStateWithEvent(State& state,const MDP::Event& event) const
		{
			// to do
			state.cat= StateCategory::AwaitAction();

			auto onHand = state.state_vector.pop_front();//Length is leadtime again.

			if (onHand > event)
			{//There is sufficient inventory. Satisfy order and incur holding costs
				onHand -= event;
				state.total_inv -= event;
				state.state_vector.front() += onHand;
				return onHand * h;
			}
			else
			{
				state.total_inv -= onHand;
				return (event - onHand) * p;
			}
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
			// to do
			return ((state.total_inv + action) <= MaxSystemInv && action <= MaxOrderSize) 
				   || action == 0;
		}

		MDP::State MDP::GetInitialState() const
		{
			auto inventory = Queue<int64_t>{};
			inventory.reserve(nrProducts);

			auto forecast_demand = Queue<double>{};
			forecast_demand.reserve(nrProducts);

			auto forecast_sigma = Queue<double>{};
			forecast_sigma.reserve(nrProducts);

			auto production = Queue<int64_t>{};
			production.reserve(nrProducts);
			
			for (size_t i = 0; i < nrProducts; i++)
			{
				inventory.push_back(0); 
				forecast_demand.push_back(0);
				forecast_sigma.push_back(0);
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
			vars.Get("state.forecasted_deviation", state.forecasted_deviation);
			vars.Get("state.product_ready", state.product_ready);
			vars.Get("state.used_capacity", state.used_capacity);
			vars.Get("state.production_quantity", state.production_quantity);
			return state;
		}
		DynaPlex::VarGroup MDP::State::ToVarGroup() const
		{
			DynaPlex::VarGroup vars;
			vars.Add("cat", cat);
			vars.Add("inventory_level", inventory_level);
			vars.Add("forecasted_demand", forecasted_demand);
			vars.Add("state.forecasted_deviation", forecasted_deviation);
			vars.Add("state.product_ready", product_ready);
			vars.Add("state.used_capacity", used_capacity);
			vars.Add("state.production_quantity", production_quantity);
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

