#include "mdp.h"
#include "dynaplex/erasure/mdpregistrar.h"
#include "policies.h"


namespace DynaPlex::Models {
	namespace airplane /*keep this in line with id below and with namespace name in header*/
	{
		VarGroup MDP::GetStaticInfo() const
		{
			VarGroup vars;
			//Needs to update later:
			vars.Add("valid_actions", 2);
			vars.Add("horizon_type", "finite");
			//VarGroup feats{};
			//vars.Add("features", feats);
			//vars.Add("discount_factor", discount_factor);
			return vars;
		}


		double MDP::ModifyStateWithEvent(State& state, const Event& event) const
		{
			state.cat = StateCategory::AwaitAction();
			state.PriceOfferedPerSeat = event.PriceOfferedPerSeat;

			if (state.RemainingDays == 0 || state.RemainingSeats == 0)
			{
				state.cat = StateCategory::Final();
			}
			return 0.0;
			//implement change to state
			// do not forget to update state.cat. 
			//returns costs.
		}

		double MDP::ModifyStateWithAction(MDP::State& state, int64_t action) const
		{
			if (state.RemainingDays == 0)
			{
				throw DynaPlex::Error("airplane::There should not be any sales in the last day.");
			}

			state.cat = StateCategory::AwaitEvent();

			if (action == 0)
			{// reject offer
				state.RemainingDays--;
				return 0.0;
			}
			else
			{
				if (action == 1)
				{
					// Subtract the requested seats from the remaining seats
					state.RemainingSeats--;
					if (state.RemainingSeats < 0)
						throw DynaPlex::Error("airplane::Sold too many seats.");
					// one day passes.
					state.RemainingDays--;
					double returnval = -state.PriceOfferedPerSeat;
					state.PriceOfferedPerSeat = 0.0;
					return returnval;
				}
				else
				{
					throw DynaPlex::Error("airplane::Invalid action chosen.");
				}
			}
			//implement change to state. 
			// do not forget to update state.cat. 
			//returns costs. 
		}

		DynaPlex::VarGroup MDP::State::ToVarGroup() const
		{
			DynaPlex::VarGroup vars;
			vars.Add("cat", cat);
			vars.Add("RemainingDays", RemainingDays);
			vars.Add("RemainingSeats", RemainingSeats);
			vars.Add("PriceOfferedPerSeat", PriceOfferedPerSeat);
			//add any other state variables. 
			return vars;
		}

		MDP::State MDP::GetState(const VarGroup& vars) const
		{
			State state{};			
			vars.Get("cat", state.cat);
			vars.Get("RemainingDays", state.RemainingDays);
			vars.Get("RemainingSeats", state.RemainingSeats);
			vars.Get("PriceOfferedPerSeat", state.PriceOfferedPerSeat);
			//initiate any other state variables. 
			return state;
		}

		MDP::State MDP::GetInitialState() const
		{			
			State state{};
			state.cat = StateCategory::AwaitEvent();//or AwaitAction(), depending on logic
			//initiate other variables. 
			state.PriceOfferedPerSeat = 0.0;
			state.RemainingDays = InitialDays;
			state.RemainingSeats = InitialSeats;
			return state;
		}

		MDP::MDP(const VarGroup& config)
		{
			//In principle, state variables should be initiated as follows:
			//config.Get("name_of_variable",name_of_variable); 
			config.Get("InitialDays", InitialDays);
			config.Get("InitialSeats", InitialSeats);
			PricePerSeatPerCustType = { 3000.0, 2000.0, 1000.0 };
			cust_dist = DiscreteDist::GetCustomDist({ 0.4, 0.3, 0.3 });
			//we may also have config arguments that are not mandatory, and the internal value takes on 
			// a default value if not provided. Use sparingly. 
		
		}


		MDP::Event MDP::GetEvent(RNG& rng) const {
			int64_t custType = cust_dist.GetSample(rng);
			double pricePerSeat = PricePerSeatPerCustType.at(custType);
			return Event(pricePerSeat); // Return the price related to the customer type
		}

		

		void MDP::GetFeatures(const State& state, DynaPlex::Features& features)const {
			features.Add(state.RemainingDays);
			features.Add(state.RemainingSeats);
			features.Add(state.PriceOfferedPerSeat);
		}
		
		void MDP::RegisterPolicies(DynaPlex::Erasure::PolicyRegistry<MDP>& registry) const
		{//Here, we register any custom heuristics we want to provide for this MDP.	
		 //On the generic DynaPlex::MDP constructed from this, these heuristics can be obtained
		 //in generic form using mdp->GetPolicy(VarGroup vars), with the id in var set
		 //to the corresponding id given below.
			registry.Register<RuleBasedPolicy>("rule_based",
				"The heuristic rule. ");
		}

		DynaPlex::StateCategory MDP::GetStateCategory(const State& state) const
		{
			//this typically works, but state.cat must be kept up-to-date when modifying states. 
			return state.cat;
		}

		bool MDP::IsAllowedAction(const State& state, int64_t action) const {
			if (action == 0)
			{// rejection of a customer is always allowed
				return true;
			}
			// if we haven't returned, apparently action = 1.
			// selling a seat is allowed if there is at least one seat left
			return state.RemainingSeats > 0;
		}


		void Register(DynaPlex::Registry& registry)
		{
			DynaPlex::Erasure::MDPRegistrar<MDP>::RegisterModel("airplane", 
				"A relatively simple MDP for demonstrating the interface of the model", registry);
			//To use this MDP with dynaplex, register it like so, setting name equal to namespace and directory name
			// and adding appropriate description. 
			//DynaPlex::Erasure::MDPRegistrar<MDP>::RegisterModel(
			//	"<id of mdp goes here, and should match namespace name and directory name>",
			//	"<description goes here>",
			//	registry); 
		}
	}
}

