#pragma once
#include "dynaplex/dynaplex_model_includes.h"
#include "dynaplex/modelling/discretedist.h"
#include "dynaplex/modelling/queue.h"
#include <map>

namespace DynaPlex::Models {
	namespace lot_sizing /*must be consistent everywhere for complete mdp definition and associated policies and states.*/
	{		
		class MDP
		{
		public:			
			//This is optional, if you want the discount_factor to be configurable.
			//The static MDP information returned by GetStaticMDP sets the actual discount_factor used by DynaPlex. 
			//if not provided, defaults to 1.0.  
			double  discount_factor;

			//Other MDP variables:
			double penaltyCost, holdingCost, setupCost, initialForecast, initialSigma, smoothingParameter, inventoryThresholdAMBS, backorderThresholdAMBS;
			int64_t setupTime, capacity, nrProducts, setupThresholdAMBS;

			struct SKU
			{
				int64_t sku_number;
				double forecasted_demand;
				double forecasted_deviation;
				int64_t inventory_level;
				int64_t production_quantity;
				int64_t setup_indicator;

				void AddSKUToFeatures(DynaPlex::Features& feats) const
				{
					feats.Add(forecasted_demand);
					feats.Add(forecasted_deviation);
					feats.Add(inventory_level);
					feats.Add(production_quantity);
					feats.Add(setup_indicator);
				}

				DynaPlex::VarGroup ToVarGroup() const {
					DynaPlex::VarGroup vars;
					vars.Add("sku_number", sku_number);
					vars.Add("forecasted_demand", forecasted_demand);
					vars.Add("forecasted_deviation", forecasted_deviation);
					vars.Add("inventory_level", inventory_level);
					vars.Add("production_quantity", production_quantity);
					vars.Add("setup_indicator", setup_indicator);
					return vars;
				}
				SKU() {}

				explicit SKU(const DynaPlex::VarGroup& vars)
				{
					vars.Get("sku_number", sku_number);
					vars.Get("forecasted_demand", forecasted_demand);
					vars.Get("forecasted_deviation", forecasted_deviation);
					vars.Get("inventory_level", inventory_level);
					vars.Get("production_quantity", production_quantity);
					vars.Get("setup_indicator", setup_indicator);
				}
				bool operator==(const SKU& other) const = default;

			};
			
			std::vector<int64_t> ActionsList;
	
			//A state is a struct (or class) that represents state information for the MDP:
			struct State {
				//State category keeps track of what should happen next to this state:
				// an event, an action, or maybe the MDP reached a final state. It will
				//typically be convenient to have this member variable in the state, as this will
				//make GetStateCategory() trivial to implement. 
				DynaPlex::StateCategory cat;


				std::vector<SKU> SKUs;

				int64_t product_currently_set_up;
				int64_t used_capacity;
				int64_t last_product_AMBS;
				std::vector<int64_t> production_plan_AMBS;
				int64_t remaining_events;
				std::vector<int64_t> new_setups;
				int64_t period_setup_costs;
				int64_t period_backorder_costs;
				int64_t period_holding_costs;
				
				//declaration; for definition see mdp.cpp:
				DynaPlex::VarGroup ToVarGroup() const;
				//Defaulting this does not always work. It can be removed as only the exact solver would benefit from this
				bool operator==(const State& other) const = default;

			};
			enum class ActionType :int64_t {
				ProductSelection,
				Pass,
				QuantitySelection
			};


			struct ActionClass {
				ActionType type;
				int64_t number;
			};

			std::vector<ActionClass> actions;

			//This may be changed as needed, e.g. into struct Event, as struct State above. 
			//When defining a custom event struct (instead of a primitive like int64_t), it is _optional_
			// (typically not needed) to also add:
			// -	Event GetEvent(const VarGroup&) const;  (on MDP)
			// -    To expose DynaPlex::VarGroup ToVarGroup() const		  
			using Event = std::vector<int64_t>;


			//Remainder of the DynaPlex API:
			double ModifyStateWithAction(State&, int64_t action) const;
			double ModifyStateWithEvent(State&,const Event&) const;
			Event GetEvent(const State&, DynaPlex::RNG&) const;		
			//std::vector<std::tuple<Event, double>> EventProbabilities() const; deleted as I do not need this
			DynaPlex::VarGroup GetStaticInfo() const;			
			DynaPlex::StateCategory GetStateCategory(const State&) const;			
			bool IsAllowedAction(const State&, int64_t action) const;			
			//You may also define this with a parameter DynaPlex::RNG&, for random initial states:
			State GetInitialState() const;
			State GetState(const VarGroup&) const;		
			void RegisterPolicies(DynaPlex::Erasure::PolicyRegistry<MDP>&) const;
			void GetFeatures(const State&, DynaPlex::Features&) const;
			std::tuple<std::vector<int64_t>, int64_t> DetermineAMBSProductionPlan(State& state) const;
			double CalculateExpectedBacklogCosts(int64_t inventory, std::vector<DiscreteDist::QtyProb> pmf) const;
			//Enables all MDPs to be constructer in a uniform manner. 
			explicit MDP(const DynaPlex::VarGroup&);
		};
	}
}

