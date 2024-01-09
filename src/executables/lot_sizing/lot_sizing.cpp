#include <iostream>
#include "dynaplex/dynaplexprovider.h"
#include "dynaplex/retrievestate.h"
#include "dynaplex/models/lot_sizing/mdp.h"

using namespace DynaPlex;

void PaperResults5Products() {
	auto& dp = DynaPlexProvider::Get();

	DynaPlex::VarGroup nn_training{
		{"early_stopping_patience",25},
		{"mini_batch_size", 64},
		{"max_training_epochs", 1000},
		{"train_based_on_probs", false}
	};

	DynaPlex::VarGroup nn_architecture{
		{"type","mlp"}, //mlp - multi-layer-perceptron. 
		{"hidden_layers",DynaPlex::VarGroup::Int64Vec{256,128,128,128}} //Note: Input/output layer sizes are determined by MDP. 
	};
	int64_t num_gens = 5;

	DynaPlex::VarGroup dcl_config{
		//use defaults everywhere. 
		{"N",50000},//number of samples
		{"num_gens",num_gens},//number of neural network generations.
		{"M",2000},//rollouts per action, default is 1000. 
		{"H",50 },//horizon, i.e. number of steps for each rollout.
		{"nn_architecture",nn_architecture},
		{"nn_training",nn_training},
		{"enable_sequential_halving",true},
		{"retrain_lastgen_only",false},
		{"resume_gen",0}
	};

	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10000);

	std::vector<double> deviationValues = { 3.0 };
	std::vector<double> alphaValues = { 0.0, 0.05, 0.1 };
	std::vector<double> capValues = { 1.5, 2.5 };
	for (double dev : deviationValues) {
		for (double alphaSmoothing : alphaValues) {
			for (double capFactor : capValues) {
				// initialize the MDP
				int64_t cap = static_cast<int64_t>(5 * 2 * capFactor);
				DynaPlex::VarGroup mdp_config{
					{"id",						"lot_sizing"},
					{"penaltyCost",				9.0},
					{"holdingCost",				1.0},
					{"setupCost",				100.0},
					{"setupTime",				1},
					{"capacity",				cap},
					{"nrProducts",				5},
					{"discount_factor",			1.0},
					{"initial_mean",			2.0},
					{"initial_deviation",		dev},
					{"smoothingParameter",		alphaSmoothing},
					{"backorderThresholdAMBS",	0.0},
					{"inventoryThresholdAMBS",	0.8},
					{"setupThresholdAMBS",		2}
				};
				std::cout << mdp_config.Dump() << std::endl; // print

				// Set the rollout policy parameters
				DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
				double inventory_value;
				if (cap == 15)
				{
					inventory_value = 1.0;
				}
				else
				{
					inventory_value = 0.8;
				}
				DynaPlex::VarGroup rollout_policy{
								{"id",					"ambssuperlite"},
								{"inventory_threshold", inventory_value},
								{"backorder_threshold", 0.0},
								{"setup_threshold",		1}
				};
				auto policy = mdp->GetPolicy(rollout_policy);
				std::cout << rollout_policy.Dump() << std::endl; // print

				try
				{

					//Create a trainer for the mdp, with appropriate configuratoin. 
					auto dcl = dp.GetDCL(mdp, policy, dcl_config);
					//this trains the policy, and saves it to disk.
					dcl.TrainPolicy();
					//using a dcl instance that has same parameterization (i.e. same config, same mdp), we may recover the trained polciies.

					//This gets the policy that was trained last:
					//auto policy = dcl.GetPolicy();
					//This gets policy with specific index:
					//auto first = dcl.GetPolicy(1);
					//This gets all trained policy, as well as the initial policy, in a vector:
					auto policies = dcl.GetPolicies();

					//Compare the various trained policies:
					auto comparer = dp.GetPolicyComparer(mdp, test_config);
					auto comparison = comparer.Compare(policies);
					for (auto& VarGroup : comparison)
					{
						std::cout << VarGroup.Dump() << std::endl;
					}
				}
				catch (const std::exception& e)
				{
					std::cout << "exception: " << e.what() << std::endl;
				}
			}
		}
	}
}

void ShowTrace() {
	auto& dp = DynaPlexProvider::Get();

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
		{"backorderThresholdAMBS",	0.0},
		{"inventoryThresholdAMBS",	0.8},
		{"setupThresholdAMBS",		2}
	};

	DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
	DynaPlex::VarGroup super_lite_policy_config{
					{"id",					"ambssuperlite"},
					{"inventory_threshold", 0.9},
					{"backorder_threshold", 0.0},
					{"setup_threshold",		2}
	};
	auto policy = mdp->GetPolicy(super_lite_policy_config);

	VarGroup demonstratorVars;
	demonstratorVars.Add("max_period_count", 105);
	auto demonstrator = dp.GetDemonstrator(demonstratorVars);
	auto trace = demonstrator.GetTrace(mdp,policy);

	for (auto& vargroup : trace)
	{
		std::cout << vargroup.Dump(1) << std::endl;
	}
	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 100);

	auto heuristic_policy = mdp->GetPolicy(super_lite_policy_config);

	// Create the results
	auto comparer = dp.GetPolicyComparer(mdp, test_config);
	DynaPlex::VarGroup PolicyResults = comparer.Assess(heuristic_policy);
}

void GetPolicyKPIs() {
	auto& dp = DynaPlexProvider::Get();
	auto& system = dp.System();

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
		{"backorderThresholdAMBS",	0.0},
		{"inventoryThresholdAMBS",	0.8},
		{"setupThresholdAMBS",		2}
	};

	int64_t nrTrajectories = 1000;
	VarGroup kpis{};
	for (int64_t run = 0; run < nrTrajectories; run++) {
		DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
		std::int64_t rng_seed = run;
		using underlying_mdp = DynaPlex::Models::lot_sizing::MDP;
		Trajectory trajectory{ mdp->NumEventRNGs() };
		trajectory.SeedRNGProvider(true, rng_seed);
		mdp->InitiateState({ &trajectory, 1 });
		bool final_reached = false;

		DynaPlex::VarGroup super_lite_policy_config{
						{"id",					"ambssuperlite"},
						{"inventory_threshold", 0.9},
						{"backorder_threshold", 0.0},
						{"setup_threshold",		2}
		};
		auto policy = mdp->GetPolicy("random");

		int64_t setup_costs = 0;
		int64_t shortage_costs = 0;
		int64_t holding_costs = 0;

		while (!final_reached) {
			auto& cat = trajectory.Category;
			auto& state = DynaPlex::RetrieveState<underlying_mdp::State>(trajectory.GetState());
			if (cat.IsAwaitEvent()) {
				setup_costs += state.period_setup_costs;
				mdp->IncorporateEvent({ &trajectory, 1 });
				shortage_costs += state.period_backorder_costs;
				holding_costs += state.period_holding_costs;

			}
			else if (cat.IsAwaitAction()) {
				policy->SetAction({ &trajectory, 1 });
				mdp->IncorporateAction({ &trajectory, 1 });
			}
			else if (cat.IsFinal()) {
				final_reached = true;
			}
		}

		//just an example of storing the variable after evaluation
		std::string setupString = "setup_cost_" + std::to_string(run);
		std::string shortageString = "shortage_cost_" + std::to_string(run);
		std::string holdingString = "holding_cost_" + std::to_string(run);
		std::string totalString = "total_cost_" + std::to_string(run);
		kpis.Add(setupString, setup_costs);
		kpis.Add(shortageString, shortage_costs);
		kpis.Add(holdingString, holding_costs);
		kpis.Add(totalString, trajectory.CumulativeReturn);
	}
	auto filename = dp.System().filepath("lot_sizing", "Evaluation", "somefilerandom.json");
	kpis.SaveToFile(filename);

}

int main() {

	GetPolicyKPIs();
	return 0;
	
}

