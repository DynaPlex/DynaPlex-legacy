#include <iostream>
#include "dynaplex/dynaplexprovider.h"

using namespace DynaPlex;

int main() {

	auto& dp = DynaPlexProvider::Get();
	//retrieve MDP registered under the id string "lost_sales":
	
	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10); 

	std::vector<double> backorderThresholdValues = { 0.0, 0.1 , 0.2, 0.3, 0.4, 0.5 }; // above 0.5 is really bad
	std::vector<int64_t> setupThresholdValues = { 1, 2, 3, 4};
	std::vector<double> inventoryThresholdValues = { 0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9, 2.0};

	int64_t grid_search_num = backorderThresholdValues.size() * setupThresholdValues.size() * inventoryThresholdValues.size();
	std::vector<DynaPlex::VarGroup> varGroupsMDPs;
	varGroupsMDPs.reserve(grid_search_num);
	std::vector<DynaPlex::VarGroup> varGroupsPoliciesAMBS_Mean;
	std::vector<DynaPlex::VarGroup> varGroupsPoliciesAMBSLite_Mean;
	std::vector<DynaPlex::VarGroup> varGroupsPoliciesAMBSSuperLite_Mean;
	varGroupsPoliciesAMBS_Mean.reserve(grid_search_num);
	varGroupsPoliciesAMBSLite_Mean.reserve(grid_search_num);
	varGroupsPoliciesAMBSSuperLite_Mean.reserve(grid_search_num);
	DynaPlex::VarGroup totalResultsMDP;
	DynaPlex::VarGroup totalResultsPolicyAMBS;
	DynaPlex::VarGroup totalResultsPolicyAMBSLite;
	DynaPlex::VarGroup totalResultsPolicyAMBSSuperLite;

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
				std::cout << mdp_config.Dump() << std::endl;

				auto policy_ambs = mdp->GetPolicy("ambs");
				DynaPlex::VarGroup lite_policy_config{
					{"id",					"ambslite"},
					{"inventory_threshold", inventoryThreshold},
					{"backorder_threshold", backorderThreshold},
					{"setup_threshold",		setupThreshold}
				};

				DynaPlex::VarGroup super_lite_policy_config{
					{"id",					"ambssuperlite"},
					{"inventory_threshold", inventoryThreshold},
					{"backorder_threshold", backorderThreshold},
					{"setup_threshold",		setupThreshold}
				};

				auto policy_ambslite = mdp->GetPolicy(lite_policy_config);
				auto policy_ambssuperlite = mdp->GetPolicy(super_lite_policy_config);
				
				std::vector<DynaPlex::Policy> policyVector;
				policyVector.push_back(policy_ambs);
				policyVector.push_back(policy_ambslite);
				policyVector.push_back(policy_ambssuperlite);
				
				auto comparer = dp.GetPolicyComparer(mdp, test_config);
				std::vector<DynaPlex::VarGroup> PolicyResults = comparer.Compare(policyVector);
				std::cout << "AMBS" << PolicyResults[0].Dump() << std::endl;
				std::cout << "AMBSLite" << PolicyResults[1].Dump() << std::endl;
				std::cout << "AMBSSuperLite" << PolicyResults[2].Dump() << std::endl << std::endl;
				varGroupsMDPs.push_back(mdp_config);
				varGroupsPoliciesAMBS_Mean.push_back(PolicyResults[0]);
				varGroupsPoliciesAMBSLite_Mean.push_back(PolicyResults[1]);
				varGroupsPoliciesAMBSSuperLite_Mean.push_back(PolicyResults[2]);
				std::string mdp_config_name = "mdp_config_" + std::to_string(exp_id);
				std::string policy_results_ambs_name = "policy_results_ambs" + std::to_string(exp_id);
				std::string policy_results_ambslite_name = "policy_results_ambslite" + std::to_string(exp_id);
				std::string policy_results_ambssuperlite_name = "policy_results_ambssuperlite" + std::to_string(exp_id);
				totalResultsMDP.Add(std::to_string(exp_id), mdp_config);
				totalResultsPolicyAMBS.Add(std::to_string(exp_id), PolicyResults[0]);
				totalResultsPolicyAMBSLite.Add(std::to_string(exp_id), PolicyResults[1]);
				totalResultsPolicyAMBSSuperLite.Add(std::to_string(exp_id), PolicyResults[2]);
			}
		}
	}
	std::string file_name_save_mdp = "total_results_mdp_alpha05.txt";
	std::string file_name_save_policy_ambs = "total_results_policy_ambs_alpha05.txt";
	std::string file_name_save_policy_ambslite = "total_results_policy_ambslite_alpha05.txt";
	std::string file_name_save_policy_ambssuperlite = "total_results_policy_ambssuperlite_alpha05.txt";
	totalResultsMDP.SaveToFile(file_name_save_mdp);
	totalResultsPolicyAMBS.SaveToFile(file_name_save_policy_ambs);
	totalResultsPolicyAMBSLite.SaveToFile(file_name_save_policy_ambslite);
	totalResultsPolicyAMBSSuperLite.SaveToFile(file_name_save_policy_ambssuperlite);
	return 0;
}
