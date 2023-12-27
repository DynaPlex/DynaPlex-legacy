#include <iostream>
#include "dynaplex/dynaplexprovider.h"

using namespace DynaPlex;
int main() {

	// run and get a trace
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
		{"inventoryThresholdAMBS",	0.5},
		{"setupThresholdAMBS",		2},
		{"runningAMBSPolicy",		false }
	};

	DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
	DynaPlex::VarGroup super_lite_policy_config{
					{"id",					"ambssuperlite"},
					{"inventory_threshold", 0.7},
					{"backorder_threshold", 0.8},
					{"setup_threshold",		1}
	};
	auto policy = mdp->GetPolicy(super_lite_policy_config);
	
	/*
	VarGroup demonstratorVars;
	demonstratorVars.Add("max_period_count", 105);
	auto demonstrator = dp.GetDemonstrator(demonstratorVars);
	auto trace = demonstrator.GetTrace(mdp,policy);

	for (auto& vargroup : trace)
	{
		std::cout << vargroup.Dump(1) << std::endl;
	}
	

	return 0;
	*/
	
	DynaPlex::VarGroup nn_training{
		{"early_stopping_patience",25},
		{"mini_batch_size", 64},
		{"max_training_epochs", 1000},
		{"train_based_on_probs", false}
	};

	DynaPlex::VarGroup nn_architecture{
		{"type","mlp"},//mlp - multi-layer-perceptron. 
		{"hidden_layers",DynaPlex::VarGroup::Int64Vec{128,128,64}}//Note: Input/output layer sizes are determined by MDP. 
	};
	int64_t num_gens=4;

	DynaPlex::VarGroup dcl_config{
		//use defaults everywhere. 
		{"N",100},//number of samples
		{"num_gens",num_gens},//number of neural network generations.
		{"M",100},//rollouts per action, default is 1000. 
		{"H",10 },//horizon, i.e. number of steps for each rollout.
		{"nn_architecture",nn_architecture},
		{"nn_training",nn_training},
		{"enable_sequential_halving",true},
		{"retrain_lastgen_only",false},
		{"resume_gen",0}
	};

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
		auto comparer = dp.GetPolicyComparer(mdp);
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
	return 0;
	
	
	
}
