#include <iostream>
#include "dynaplex/dynaplexprovider.h"

using namespace DynaPlex;

int main() {

	auto& dp = DynaPlexProvider::Get();
	//retrieve MDP registered under the id string "lost_sales":
	
	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 250); 

	std::vector<double> backorderThresholdValues = { 0.0 };// , 0.1, 0.2, 0.3, 0.4, 0.5}; // above 0.5 is really bad
	std::vector<int64_t> setupThresholdValues = { 1, 2, 3, 4};
	std::vector<double> inventoryThresholdValues = { 0.5 }; // , 0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9, 2.0};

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

				auto policy_ambslite = mdp->GetPolicy(lite_policy_config);
				
				std::vector<DynaPlex::Policy> policyVector;
				policyVector.push_back(policy_ambs);
				policyVector.push_back(policy_ambslite);
				
				auto comparer = dp.GetPolicyComparer(mdp, test_config);
				std::vector<DynaPlex::VarGroup> PolicyResults = comparer.Compare(policyVector);
				std::cout << "AMBS" << PolicyResults[0].Dump() << std::endl;
				std::cout << "AMBSLite" << PolicyResults[1].Dump() << std::endl;
				varGroupsMDPs.push_back(mdp_config);
				varGroupsPoliciesAMBS_Mean.push_back(PolicyResults[0]);
				varGroupsPoliciesAMBSLite_Mean.push_back(PolicyResults[1]);
				totalResultsMDP.Add(std::to_string(exp_id), mdp_config);
				totalResultsPolicyAMBS.Add(std::to_string(exp_id), PolicyResults[0]);
				totalResultsPolicyAMBSLite.Add(std::to_string(exp_id), PolicyResults[1]);
			}
		}
	}

	std::vector<double> meanDemandValues = { 0.0, 0.5, 1.0, 1.5, 2.0, 3.0 }; // above 0.5 is really bad
	std::vector<double> sigmaDemandValues = { 0.0, 0.5, 1.0, 1.5, 2.0, 3.0};
	std::vector<double> eoqFactorValues = { 1.0 };
	for (int64_t setup_threshold : setupThresholdValues) {
		for (double mean_demand : meanDemandValues) {
			for (double sigma_demand : sigmaDemandValues) {
				for (double eoq_factor : eoqFactorValues) {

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
						{"backorderThresholdAMBS",	0.1},
						{"inventoryThresholdAMBS",	1.0},
						{"setupThresholdAMBS",		setup_threshold}
					};

					DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
					std::cout << "New setting --- " << std::to_string(exp_id) << std::endl;
					std::cout << mdp_config.Dump() << std::endl;

					DynaPlex::VarGroup super_lite_policy_config{
						{"id",				"ambssuperlite"},
						{"mean_demand",		mean_demand},
						{"sigma_demand",	sigma_demand},
						{"eoq_factor",		eoq_factor},
						{"setup_threshold",	setup_threshold}
					};

					auto policy_ambssuperlite = mdp->GetPolicy(super_lite_policy_config);
					auto random_policy = mdp->GetPolicy("random");
					std::vector<DynaPlex::Policy> policyVector;
					policyVector.push_back(random_policy);
					policyVector.push_back(policy_ambssuperlite);

					auto comparer = dp.GetPolicyComparer(mdp, test_config);
					std::vector<DynaPlex::VarGroup> PolicyResults = comparer.Compare(policyVector);
					std::cout << "RandomPolicy" << PolicyResults[0].Dump() << std::endl << std::endl;
					std::cout << "AMBSSuperLite" << PolicyResults[1].Dump() << std::endl << std::endl;
					varGroupsMDPs.push_back(mdp_config);
					varGroupsPoliciesAMBSSuperLite_Mean.push_back(PolicyResults[1]);
					totalResultsMDP.Add(std::to_string(exp_id), mdp_config);
					totalResultsPolicyAMBSSuperLite.Add(std::to_string(exp_id), PolicyResults[1]);
				}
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
