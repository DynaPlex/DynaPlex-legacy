#include <iostream>
#include "dynaplex/dynaplexprovider.h"

using namespace DynaPlex;

int main() {

	auto& dp = DynaPlexProvider::Get();	
	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 1000); 

	// Grid search for AMBS heuristics
	/*
	std::vector<double> backorderThresholdValues = {0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0}; // above 0.5 is really bad
	//std::vector<int64_t> setupThresholdValues = { 1, 2 , 3, 4};
	std::vector<double> inventoryThresholdValues = { 0.5, 0.6 ,0.7 , 0.8, 0.9, 1.0, 1.1, 1.2, 1.3, 1.4, 1.5, 1.6, 1.7, 1.8, 1.9, 2.0};
	std::vector<int64_t> productValues = {  5, 10 };
	std::vector<double> deviationValues = { 1.0, 4.0 };
	std::vector<double> alphaValues = { 0.0 };
	std::vector<double> capValues = { 1.1, 1.5 };
	//std::vector<double> inventoryThresholdValues;
	*/
	// Grid search for AMBS Super Lite heuristics
	
	std::vector<double> backorderThresholdValues = { 0.0, 0.25, 0.5, 1.25, 1.5, 1.75, 2.0, 2.25, 2.5, 2.75, 3.0}; 
	//std::vector<int64_t> setupThresholdValues = { 1, 2 , 3, 4};
	std::vector<double> inventoryThresholdValues = { 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0, 1.1, 1.2 };
	std::vector<int64_t> productValues = { 5, 10 };
	std::vector<double> deviationValues = { 1.0, 4.0 };
	std::vector<double> alphaValues = { 0.0 };
	std::vector<double> capValues = { 1.1, 1.5 };
	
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
					for (int64_t i = 1; i < std::min(static_cast<int64_t>(5), products); i++) {
						setupThresholdValues.push_back(i);
					}
					// AMBS
					/*
					if (dev == 1.0)
					{
						inventoryThresholdValues = { 0.5, 0.6 ,0.7 , 0.8, 0.9, 1.0 };
					}
					else
					{
						inventoryThresholdValues = { 0.8, 0.9, 1.0, 1.25, 1.5, 2.0, 2.25, 2.5 };
					}
					*/
					for (int64_t setupThreshold : setupThresholdValues) {
						for (double backorderThreshold : backorderThresholdValues) {
							for (double inventoryThreshold : inventoryThresholdValues) {
								exp_id++;
								int64_t cap = static_cast<int64_t>(products * 4 * capFactor);
								DynaPlex::VarGroup mdp_config{
									{"id",						"lot_sizing"},
									{"penaltyCost",				9.0},
									{"holdingCost",				1.0},
									{"setupCost",				200.0},
									{"setupTime",				0},
									{"capacity",				cap},
									{"nrProducts",				products},
									{"discount_factor",			1.0},
									{"initial_mean",			4.0},
									{"initial_deviation",		dev},
									{"smoothingParameter",		alphaSmoothing},
									{"backorderThresholdAMBS",	backorderThreshold},
									{"inventoryThresholdAMBS",	inventoryThreshold},
									{"setupThresholdAMBS",		setupThreshold }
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
								totalResultsMDP.Add(std::to_string(exp_id), mdp_config);
							}
						}
					}
				}
			}
		}
	}
	
	// name everything with [nrProducts]_[low/high var]_[alpha]
	std::string file_name_policy_parameters = "total_results_paper1_policy_parameters_ambssuperlite_1000_newactions_v5.txt";
	std::string file_name_save_policy_results =	"total_results_paper1_policy_ambssuperlite_1000_newactions_v5.txt";
	std::string file_name_save_mdp_parameters = "total_results_paper1_mdp_ambssuperlite_1000_newactions_v5.txt";
	totalResultsPolicyParameters.SaveToFile(file_name_policy_parameters);
	totalResultsPolicy.SaveToFile(file_name_save_policy_results);
	totalResultsMDP.SaveToFile(file_name_save_mdp_parameters);

	return 0;
}
