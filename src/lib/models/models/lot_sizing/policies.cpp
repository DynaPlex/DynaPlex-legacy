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
				std::vector<int64_t> actionQuantities(mdp->ActionsList.begin() + mdp->nrProducts + 1, mdp->ActionsList.end());
				// make sure that the production quantity is rounded to the nearest integer that is possible
				if (productionQuantity <= 20) 
				{
					actionSelected.number = productionQuantity;
				}
				else 
				{
					int64_t ClosestDistance = std::abs(actionQuantities[20] - productionQuantity);
					int64_t ClosestIndex = 20;
					for (int64_t i = 21; i < actionQuantities.size(); i++) {
						int64_t CurrentDistance = std::abs(actionQuantities[i] - productionQuantity);
						if (CurrentDistance < ClosestDistance) {
							ClosestDistance = CurrentDistance;
							ClosestIndex = i;
						}
					}
					actionSelected.number = actionQuantities[ClosestIndex];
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
	}
}