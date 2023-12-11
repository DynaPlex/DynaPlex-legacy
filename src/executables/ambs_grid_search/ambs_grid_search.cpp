#include <iostream>
#include "dynaplex/dynaplexprovider.h"

using namespace DynaPlex;

int main() {

	auto& dp = DynaPlexProvider::Get();
	//retrieve MDP registered under the id string "lost_sales":
	
	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 2); 

	std::vector<double> backorderThresholdValues = { 0.0, 0.1 };// , 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0 };
	std::vector<int64_t> setupThresholdValues = { 1, 2 }; // , 3, 4};
	std::vector<double> inventoryThresholdValues = { 0.5, 0.6 };//, //, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5};

	int64_t grid_search_num = backorderThresholdValues.size() * setupThresholdValues.size() * inventoryThresholdValues.size();
	std::vector<DynaPlex::VarGroup> varGroupsMDPs;
	varGroupsMDPs.reserve(grid_search_num);
	std::vector<DynaPlex::VarGroup> varGroupsPolicies_Mean;
	varGroupsPolicies_Mean.reserve(grid_search_num);
	DynaPlex::VarGroup totalResultsMDP;
	DynaPlex::VarGroup totalResultsPolicy;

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
					{"smoothingParameter",		0.05},
					{"backorderThresholdAMBS",	backorderThreshold},
					{"inventoryThresholdAMBS",	inventoryThreshold},
					{"setupThresholdAMBS",		setupThreshold}
				};

				DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
				std::cout << "New setting --- " << std::to_string(exp_id) << std::endl;
				std::cout << mdp_config.Dump();

				auto policy = mdp->GetPolicy("ambs");

				auto comparer = dp.GetPolicyComparer(mdp, test_config);
				DynaPlex::VarGroup PolicyResults = comparer.Assess(policy);
				
				std::cout << PolicyResults.Dump() << std::endl << std::endl;
				varGroupsMDPs.push_back(mdp_config);
				varGroupsPolicies_Mean.push_back(PolicyResults);
				std::string mdp_config_name = "mdp_config_" + std::to_string(exp_id);
				std::string policy_results_name = "policy_results_" + std::to_string(exp_id);
				totalResultsMDP.Add(std::to_string(exp_id), mdp_config);
				totalResultsPolicy.Add(std::to_string(exp_id), PolicyResults);

			}
		}
	}
	//std::string file_name_save_mdp = "total_results_mdp_alpha0.txt";
	//std::string file_name_save_policy = "total_results_policy_alpha0.txt";
	//totalResultsMDP.SaveToFile(file_name_save_mdp);
	//totalResultsPolicy.SaveToFile(file_name_save_policy);
	return 0;
}
