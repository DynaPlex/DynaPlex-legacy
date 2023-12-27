#include <iostream>
#include "dynaplex/dynaplexprovider.h"

using namespace DynaPlex;

int main() {

	auto& dp = DynaPlexProvider::Get();	
	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10000); 

	// Grid search for heuristics
	std::vector<double> backorderThresholdValues = { 0.8 }; // 0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9, 2.0}; // above 0.5 is really bad
	std::vector<int64_t> setupThresholdValues = { 1 };// , 3, 4};
	std::vector<double> inventoryThresholdValues = { 0.7 }; // , 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9, 2.0};
	int64_t grid_search_num = backorderThresholdValues.size() * setupThresholdValues.size() * inventoryThresholdValues.size();
	
	// creating vargroups
	DynaPlex::VarGroup totalResultsPolicy;
	DynaPlex::VarGroup totalResultsPolicyParameters;

	int64_t exp_id = 0;
	for (int64_t setupThreshold : setupThresholdValues) {
		for (double backorderThreshold : backorderThresholdValues) {
			for (double inventoryThreshold : inventoryThresholdValues) {
				exp_id++;
				DynaPlex::VarGroup mdp_config{
					{"id",						"lot_sizing"},
					{"penaltyCost",				9.0},
					{"holdingCost",				1.0},
					{"setupCost",				100.0},
					{"setupTime",				1},
					{"capacity",				15},
					{"nrProducts",				5},
					{"discount_factor",			1.0},
					{"initial_mean",			2.0},
					{"initial_deviation",		1.0},
					{"smoothingParameter",		0.0},
					{"backorderThresholdAMBS",	backorderThreshold},
					{"inventoryThresholdAMBS",	inventoryThreshold},
					{"setupThresholdAMBS",		setupThreshold},
					{"runningAMBSPolicy",		false }
				};

				DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
				std::cout << "New setting --- " << std::to_string(exp_id) << std::endl;
				std::cout << mdp_config.Dump() << std::endl;

				// Choose the policy
				DynaPlex::VarGroup policy_config{
					{"id",					"ambssuperlite"},
					{"inventory_threshold", inventoryThreshold},
					{"backorder_threshold", backorderThreshold},
					{"setup_threshold",		setupThreshold}
				};
				auto heuristic_policy = mdp->GetPolicy(policy_config);
				
				// Create the results
				auto comparer = dp.GetPolicyComparer(mdp, test_config);
				DynaPlex::VarGroup PolicyResults = comparer.Assess(heuristic_policy);
				std::cout << "HeuristicPolicy" << PolicyResults.Dump() << std::endl;
				totalResultsPolicy.Add(std::to_string(exp_id), PolicyResults);
				totalResultsPolicyParameters.Add(std::to_string(exp_id), policy_config);
			}
		}
	}
	
	// name everything with [nrProducts]_[low/high var]_[alpha]
	std::string file_name_policy_parameters = "total_results_policy_parameters_5_low_0.txt";
	std::string file_name_save_policy_results =	"total_results_policy_5_low_0.txt";
	totalResultsPolicyParameters.SaveToFile(file_name_policy_parameters);
	totalResultsPolicy.SaveToFile(file_name_save_policy_results);

	return 0;
}
