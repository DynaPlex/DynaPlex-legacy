#include <iostream>
#include <cmath>
#include "dynaplex/dynaplexprovider.h"

using namespace DynaPlex;

int main() {

	auto& dp = DynaPlexProvider::Get();	
	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 1000); 
	test_config.Add("periods_per_trajectory", 100);

	// For AMBS and rollout, the grid values are
	// BACKORDERS: 0.0-0.5 for both
	// INVENTORY: 0.5-1.5
	// SETUPS (half of K, with max at 6)
	std::vector<double> backorderThresholdValues = { 0.0, 0.1, 0.2, 0.3, 0.4, 0.5}; 
	std::vector<double> inventoryThresholdValues = { 0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5 };
	
	// Settings that we are looking at
	std::vector<int64_t> productValues = {  5, 10, 15, 20 };
	std::vector<double> deviationValues = { 1.0, 2.0 };
	std::vector<double> alphaValues = { 0.0, 0.025, 0.05 };
	std::vector<double> capValues = { 1.5, 2.5};
	double meanDemand = 2.0;
	int64_t setupTime = 1;
	double setupCost = 100;
	bool isNonStationary = true;
	bool isAMBS = true;

	
	// creating vargroups
	DynaPlex::VarGroup totalResultsPolicy;
	DynaPlex::VarGroup totalResultsPolicyParameters;
	DynaPlex::VarGroup totalResultsMDP;
	int64_t exp_id = 0;
	for (int64_t products : productValues) {
		for (double dev : deviationValues) {
			for (double alphaSmoothing : alphaValues) {
				for (double capFactor : capValues) {
					std::vector<int64_t> setupThresholdValues;
					for (int64_t i = 1; i < std::min<int64_t>(6, static_cast<int64_t>(std::ceil(static_cast<double>(products) / 2.0))); i++) {
						setupThresholdValues.push_back(i);
					}
					for (int64_t setupThreshold : setupThresholdValues) {
						for (double backorderThreshold : backorderThresholdValues) {
							for (double inventoryThreshold : inventoryThresholdValues) {
								exp_id++;
								std::cout << exp_id << " ";
								int64_t cap = static_cast<int64_t>(products * meanDemand * capFactor);
								DynaPlex::VarGroup mdp_config{
									{"id",						"lot_sizing"},
									{"penaltyCost",				9.0},
									{"holdingCost",				1.0},
									{"setupCost",				setupCost},
									{"setupTime",				setupTime},
									{"capacity",				cap},
									{"nrProducts",				products},
									{"initial_mean",			meanDemand},
									{"initial_deviation",		dev},
									{"smoothingParameter",		alphaSmoothing},
									{"backorderThresholdAMBS",	backorderThreshold},
									{"inventoryThresholdAMBS",	inventoryThreshold},
									{"setupThresholdAMBS",		setupThreshold },
									{"isNonStationary",			isNonStationary},
									{"isAMBS",					isAMBS}
								};
								std::cout << "mdp initialized" << std::endl;
								DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
								std::cout << "New setting --- " << std::to_string(exp_id) << std::endl;
								std::cout << mdp_config.Dump() << std::endl;

								// Choose the policy
								DynaPlex::VarGroup policy_config;
								if (isAMBS)
								{
									policy_config = DynaPlex::VarGroup{
										{"id",					"ambs"},
										{"inventory_threshold", inventoryThreshold},
										{"backorder_threshold", backorderThreshold},
										{"setup_threshold",		setupThreshold}
									};
								}
								else
								{
									policy_config = DynaPlex::VarGroup{
										{"id",					"rollout"},
										{"inventory_threshold", inventoryThreshold},
										{"backorder_threshold", backorderThreshold},
										{"setup_threshold",		setupThreshold}
									};
								}
								
								auto heuristic_policy = mdp->GetPolicy(policy_config);

								// Create the results
								auto comparer = dp.GetPolicyComparer(mdp, test_config);
								DynaPlex::VarGroup PolicyResults = comparer.Assess(heuristic_policy);
								std::cout << "HeuristicPolicy" << PolicyResults.Dump() << std::endl;
								totalResultsPolicy.Add(std::to_string(exp_id), PolicyResults);
								totalResultsPolicyParameters.Add(std::to_string(exp_id), policy_config);
								totalResultsMDP.Add(std::to_string(exp_id), mdp_config);
							}
						}
					}
				}
			}
		}
	}
	
	// name everything with name of policy, nr trajectories, etc.
	std::string file_name_save_policy_results = "total_results_policy_nonstat_";
	file_name_save_policy_results += (isNonStationary ? "1" : "0") + std::string("_ambs_") + (isAMBS ? "1" : "0") + std::string(".txt");
	std::string file_name_save_mdp_parameters = "total_results_mdp_nonstat_";
	file_name_save_mdp_parameters += (isNonStationary ? "1" : "0") + std::string("_ambs_") + (isAMBS ? "1" : "0") + std::string(".txt");
	totalResultsPolicy.SaveToFile(file_name_save_policy_results);
	totalResultsMDP.SaveToFile(file_name_save_mdp_parameters);

	return 0;
}
