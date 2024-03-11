#include <iostream>
#include "dynaplex/dynaplexprovider.h"
#include "dynaplex/retrievestate.h"
#include "dynaplex/models/lot_sizing/mdp.h"

using namespace DynaPlex;

void NonStationarySettingsK5() {
	auto& dp = DynaPlexProvider::Get();

	DynaPlex::VarGroup nn_training{
		{"early_stopping_patience",25},
		{"mini_batch_size", 64},
		{"max_training_epochs", 1000},
		{"train_based_on_probs", false}
	};

	DynaPlex::VarGroup nn_architecture{
		{"type","mlp"}, //mlp - multi-layer-perceptron. 
		{"hidden_layers",DynaPlex::VarGroup::Int64Vec{128,128}} //Note: Input/output layer sizes are determined by MDP. 
	};
	int64_t num_gens = 5;

	DynaPlex::VarGroup dcl_config{
		//use defaults everywhere. 
		{"N",150000},//number of samples
		{"num_gens",num_gens},//number of neural network generations.
		{"M",1000},//rollouts per action, default is 1000. 
		{"H",30 },//horizon, i.e. number of steps for each rollout.
		{"nn_architecture",nn_architecture},
		{"nn_training",nn_training},
		{"enable_sequential_halving",true},
		{"retrain_lastgen_only",false},
		{"resume_gen",0}
	};

	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10000);
	test_config.Add("periods_per_trajectory", 100);

	std::vector<double> deviationValues = { 1.0, 2.0 };
	std::vector<int64_t> prodValues = { 5 };
	std::vector<double> capValues = { 1.5, 2.5 };
	std::vector<double> alphaValues = { 0.0, 0.025, 0.05 };
	for (double dev : deviationValues) {
		for (double prods : prodValues) {
			for (double capFactor : capValues) {
				for (double alpha : alphaValues) {

					// Define rollout policy parameters
					double inventory_value;
					double backorder_value = 0.0;
					int64_t setup_value = 1;

					if (capFactor == 1.5) {
						inventory_value = 0.9;
					}
					else if (dev == 2.0 && alpha == 0.05) {
						inventory_value = 0.7;
					}
					else {
						inventory_value = 0.8;
					}
					DynaPlex::VarGroup rollout_policy{
						{"id",					"rollout"},
						{"inventory_threshold", inventory_value},
						{"backorder_threshold", backorder_value},
						{"setup_threshold",		setup_value}
					};

					// initialize the MDP
					std::cout << "new experiment " << std::endl;
					int64_t nr_products = prods;
					int64_t cap = static_cast<int64_t>(nr_products * 2 * capFactor);
					DynaPlex::VarGroup mdp_config{
						{"id",						"lot_sizing"},
						{"penaltyCost",				9.0},
						{"holdingCost",				1.0},
						{"setupCost",				100.0},
						{"setupTime",				1},
						{"capacity",				cap},
						{"nrProducts",				nr_products},
						{"initial_mean",			2.0},
						{"initial_deviation",		dev},
						{"smoothingParameter",		alpha},
						{"backorderThresholdAMBS",  backorder_value},
						{"inventoryThresholdAMBS",	inventory_value},
						{"setupThresholdAMBS",		setup_value},
						{"isNonStationary",			true},
						{"isAMBS", 					false}
					};
					std::cout << mdp_config.Dump() << std::endl; // print

					DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
					auto policy = mdp->GetPolicy(rollout_policy);
					std::cout << rollout_policy.Dump() << std::endl; // print

					try
					{

						//Create a trainer for the mdp, with appropriate configuratoin. 
						auto dcl = dp.GetDCL(mdp, policy, dcl_config);
						//this trains the policy, and saves it to disk.
						dcl.TrainPolicy();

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
}

void NonStationarySettingsK10() {
	auto& dp = DynaPlexProvider::Get();

	DynaPlex::VarGroup nn_training{
		{"early_stopping_patience",25},
		{"mini_batch_size", 64},
		{"max_training_epochs", 1000},
		{"train_based_on_probs", false}
	};

	DynaPlex::VarGroup nn_architecture{
		{"type","mlp"}, //mlp - multi-layer-perceptron. 
		{"hidden_layers",DynaPlex::VarGroup::Int64Vec{256,256}} //Note: Input/output layer sizes are determined by MDP. 
	};
	int64_t num_gens = 5;

	DynaPlex::VarGroup dcl_config{
		//use defaults everywhere. 
		{"N",300000},//number of samples
		{"num_gens",num_gens},//number of neural network generations.
		{"M",1000},//rollouts per action, default is 1000. 
		{"H",30 },//horizon, i.e. number of steps for each rollout.
		{"nn_architecture",nn_architecture},
		{"nn_training",nn_training},
		{"enable_sequential_halving",true},
		{"retrain_lastgen_only",false},
		{"resume_gen",0}
	};

	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10000);
	test_config.Add("periods_per_trajectory", 100);

	std::vector<double> deviationValues = { 1.0, 2.0 };
	std::vector<int64_t> prodValues = { 10 };
	std::vector<double> capValues = { 1.5, 2.5 };
	std::vector<double> alphaValues = { 0.025};
	for (double dev : deviationValues) {
		for (double prods : prodValues) {
			for (double capFactor : capValues) {
				for (double alpha : alphaValues) {

					// Define rollout policy parameters
					double inventory_value;
					double backorder_value;
					int64_t setup_value;

					//setup
					if (capFactor == 2.5) {
						setup_value = 2;
					}
					else {
						setup_value = 1;
					}

					//backorder
					if (capFactor == 1.5 && dev == 1.0 && alpha == 0.025) {
						backorder_value = 0.1;
					}
					else if (capFactor == 1.5 && dev == 1.0 && alpha == 0.05) {
						backorder_value = 0.2;
					}
					else if (capFactor == 1.5 && dev == 2.0 && alpha == 0.05) {
						backorder_value = 0.1;
					}
					else {
						backorder_value = 0.0;
					}

					//inventory
					if (alpha == 0.0) {
						inventory_value = 0.9;
					}
					else if (capFactor == 1.5 && dev == 2.0) {
						inventory_value = 0.9;
					}
					else {
						inventory_value = 0.8;
					}

					DynaPlex::VarGroup rollout_policy{
						{"id",					"rollout"},
						{"inventory_threshold", inventory_value},
						{"backorder_threshold", backorder_value},
						{"setup_threshold",		setup_value}
					};

					// initialize the MDP
					std::cout << "new experiment " << std::endl;
					int64_t nr_products = prods;
					int64_t cap = static_cast<int64_t>(nr_products * 2 * capFactor);
					DynaPlex::VarGroup mdp_config{
						{"id",						"lot_sizing"},
						{"penaltyCost",				9.0},
						{"holdingCost",				1.0},
						{"setupCost",				100.0},
						{"setupTime",				1},
						{"capacity",				cap},
						{"nrProducts",				nr_products},
						{"initial_mean",			2.0},
						{"initial_deviation",		dev},
						{"smoothingParameter",		alpha},
						{"backorderThresholdAMBS",  backorder_value},
						{"inventoryThresholdAMBS",	inventory_value},
						{"setupThresholdAMBS",		setup_value},
						{"isNonStationary",			true},
						{"isAMBS", 					false}
					};
					std::cout << mdp_config.Dump() << std::endl; // print

					DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
					auto policy = mdp->GetPolicy(rollout_policy);
					std::cout << rollout_policy.Dump() << std::endl; // print

					try
					{

						//Create a trainer for the mdp, with appropriate configuratoin. 
						auto dcl = dp.GetDCL(mdp, policy, dcl_config);
						//this trains the policy, and saves it to disk.
						dcl.TrainPolicy();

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
}

void NonStationarySettingsK15() {
	auto& dp = DynaPlexProvider::Get();

	DynaPlex::VarGroup nn_training{
		{"early_stopping_patience",25},
		{"mini_batch_size", 64},
		{"max_training_epochs", 1000},
		{"train_based_on_probs", false}
	};

	DynaPlex::VarGroup nn_architecture{
		{"type","mlp"}, //mlp - multi-layer-perceptron. 
		{"hidden_layers",DynaPlex::VarGroup::Int64Vec{256,256}} //Note: Input/output layer sizes are determined by MDP. 
	};
	int64_t num_gens = 5;

	DynaPlex::VarGroup dcl_config{
		//use defaults everywhere. 
		{"N",300000},//number of samples
		{"num_gens",num_gens},//number of neural network generations.
		{"M",1000},//rollouts per action, default is 1000. 
		{"H",30 },//horizon, i.e. number of steps for each rollout.
		{"nn_architecture",nn_architecture},
		{"nn_training",nn_training},
		{"enable_sequential_halving",true},
		{"retrain_lastgen_only",false},
		{"resume_gen",0}
	};

	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10000);
	test_config.Add("periods_per_trajectory", 100);

	std::vector<double> deviationValues = { 1.0, 2.0 };
	std::vector<int64_t> prodValues = { 15 };
	std::vector<double> capValues = { 1.5, 2.5 };
	std::vector<double> alphaValues = { 0.0};
	for (double dev : deviationValues) {
		for (double prods : prodValues) {
			for (double capFactor : capValues) {
				for (double alpha : alphaValues) {

					// Define rollout policy parameters
					double inventory_value;
					double backorder_value = 0.0;
					int64_t setup_value;

					//setup
					if (capFactor == 2.5 && dev == 1.0 && alpha == 0.0) {
						setup_value = 3;
					}
					else {
						setup_value = 2;
					}

					//inventory
					if (alpha == 0.0) {
						inventory_value = 0.9;
					}
					else {
						inventory_value = 0.8;
					}

					DynaPlex::VarGroup rollout_policy{
						{"id",					"rollout"},
						{"inventory_threshold", inventory_value},
						{"backorder_threshold", backorder_value},
						{"setup_threshold",		setup_value}
					};

					// initialize the MDP
					std::cout << "new experiment " << std::endl;
					int64_t nr_products = prods;
					int64_t cap = static_cast<int64_t>(nr_products * 2 * capFactor);
					DynaPlex::VarGroup mdp_config{
						{"id",						"lot_sizing"},
						{"penaltyCost",				9.0},
						{"holdingCost",				1.0},
						{"setupCost",				100.0},
						{"setupTime",				1},
						{"capacity",				cap},
						{"nrProducts",				nr_products},
						{"initial_mean",			2.0},
						{"initial_deviation",		dev},
						{"smoothingParameter",		alpha},
						{"backorderThresholdAMBS",  backorder_value},
						{"inventoryThresholdAMBS",	inventory_value},
						{"setupThresholdAMBS",		setup_value},
						{"isNonStationary",			true},
						{"isAMBS", 					false}
					};
					std::cout << mdp_config.Dump() << std::endl; // print

					DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
					auto policy = mdp->GetPolicy(rollout_policy);
					std::cout << rollout_policy.Dump() << std::endl; // print

					try
					{

						//Create a trainer for the mdp, with appropriate configuratoin. 
						auto dcl = dp.GetDCL(mdp, policy, dcl_config);
						//this trains the policy, and saves it to disk.
						dcl.TrainPolicy();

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
}

void NonStationarySettingsK20() {
	auto& dp = DynaPlexProvider::Get();

	DynaPlex::VarGroup nn_training{
		{"early_stopping_patience",25},
		{"mini_batch_size", 64},
		{"max_training_epochs", 1000},
		{"train_based_on_probs", false}
	};

	DynaPlex::VarGroup nn_architecture{
		{"type","mlp"}, //mlp - multi-layer-perceptron. 
		{"hidden_layers",DynaPlex::VarGroup::Int64Vec{128,128}} //Note: Input/output layer sizes are determined by MDP. 
	};
	int64_t num_gens = 5;

	DynaPlex::VarGroup dcl_config{
		//use defaults everywhere. 
		{"N",150000},//number of samples
		{"num_gens",num_gens},//number of neural network generations.
		{"M",1000},//rollouts per action, default is 1000. 
		{"H",30 },//horizon, i.e. number of steps for each rollout.
		{"nn_architecture",nn_architecture},
		{"nn_training",nn_training},
		{"enable_sequential_halving",true},
		{"retrain_lastgen_only",false},
		{"resume_gen",0}
	};

	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10000);
	test_config.Add("periods_per_trajectory", 100);

	std::vector<double> deviationValues = { 1.0, 2.0 };
	std::vector<int64_t> prodValues = { 20 };
	std::vector<double> capValues = { 1.5, 2.5 };
	std::vector<double> alphaValues = { 0.0, 0.025, 0.05 };
	for (double dev : deviationValues) {
		for (double prods : prodValues) {
			for (double capFactor : capValues) {
				for (double alpha : alphaValues) {

					// Define rollout policy parameters
					double inventory_value;
					double backorder_value = 0.0;
					int64_t setup_value;

					//setup
					if (capFactor == 2.5 && dev == 1.0 && alpha == 0.0) {
						setup_value = 4;
					}
					else if (capFactor = 1.5 && dev == 2.0 && alpha > 0.0) {
						setup_value = 2;
					}
					else {
						setup_value = 3;
					}

					//inventory
					if (capFactor == 2.5 && alpha == 0.0) {
						inventory_value = 0.9;
					}
					else {
						inventory_value = 0.8;
					}

					DynaPlex::VarGroup rollout_policy{
						{"id",					"rollout"},
						{"inventory_threshold", inventory_value},
						{"backorder_threshold", backorder_value},
						{"setup_threshold",		setup_value}
					};

					// initialize the MDP
					std::cout << "new experiment " << std::endl;
					int64_t nr_products = prods;
					int64_t cap = static_cast<int64_t>(nr_products * 2 * capFactor);
					DynaPlex::VarGroup mdp_config{
						{"id",						"lot_sizing"},
						{"penaltyCost",				9.0},
						{"holdingCost",				1.0},
						{"setupCost",				100.0},
						{"setupTime",				1},
						{"capacity",				cap},
						{"nrProducts",				nr_products},
						{"initial_mean",			2.0},
						{"initial_deviation",		dev},
						{"smoothingParameter",		alpha},
						{"backorderThresholdAMBS",  backorder_value},
						{"inventoryThresholdAMBS",	inventory_value},
						{"setupThresholdAMBS",		setup_value},
						{"isNonStationary",			true},
						{"isAMBS", 					false}
					};
					std::cout << mdp_config.Dump() << std::endl; // print

					DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
					auto policy = mdp->GetPolicy(rollout_policy);
					std::cout << rollout_policy.Dump() << std::endl; // print

					try
					{

						//Create a trainer for the mdp, with appropriate configuratoin. 
						auto dcl = dp.GetDCL(mdp, policy, dcl_config);
						//this trains the policy, and saves it to disk.
						dcl.TrainPolicy();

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
}

void Paper1SettingsK5() {
	auto& dp = DynaPlexProvider::Get();

	DynaPlex::VarGroup nn_training{
		{"early_stopping_patience",25},
		{"mini_batch_size", 64},
		{"max_training_epochs", 1000},
		{"train_based_on_probs", false}
	};

	DynaPlex::VarGroup nn_architecture{
		{"type","mlp"}, //mlp - multi-layer-perceptron. 
		{"hidden_layers",DynaPlex::VarGroup::Int64Vec{128,128}} //Note: Input/output layer sizes are determined by MDP. 
	};
	int64_t num_gens = 5;

	DynaPlex::VarGroup dcl_config{
		//use defaults everywhere. 
		{"N",150000},//number of samples
		{"num_gens",num_gens},//number of neural network generations.
		{"M",1000},//rollouts per action, default is 1000. 
		{"H",30 },//horizon, i.e. number of steps for each rollout.
		{"nn_architecture",nn_architecture},
		{"nn_training",nn_training},
		{"enable_sequential_halving",true},
		{"retrain_lastgen_only",false},
		{"resume_gen",0}
	};

	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10000);
	test_config.Add("periods_per_trajectory", 100);

	std::vector<double> deviationValues = {  1.0, 4.0};
	std::vector<int64_t> prodValues = { 5 };
	std::vector<double> capValues = { 1.1, 1.5 };
	for (double dev : deviationValues) {
		for (double prods : prodValues) {
			for (double capFactor : capValues) {
				
				// Define rollout policy parameters
				double inventory_value;
				double backorder_value = 0.0;
				int64_t setup_value = 1;

				if (capFactor == 1.1 && dev == 1.0) {
					inventory_value = 1.0;
				}
				else if (capFactor == 1.1 && dev == 4.0) {
					inventory_value = 1.2;
				}
				else {
					inventory_value = 0.9;
				}
				DynaPlex::VarGroup rollout_policy{
				{"id",					"rollout"},
				{"inventory_threshold", inventory_value},
				{"backorder_threshold", backorder_value},
				{"setup_threshold",		setup_value}
				};

				// initialize the MDP
				std::cout << "new experiment " << std::endl;
				int64_t nr_products = prods;
				int64_t cap = static_cast<int64_t>(nr_products * 4 * capFactor);
				DynaPlex::VarGroup mdp_config{
					{"id",						"lot_sizing"},
					{"penaltyCost",				9.0},
					{"holdingCost",				1.0},
					{"setupCost",				200.0},
					{"setupTime",				0},
					{"capacity",				cap},
					{"nrProducts",				nr_products},
					{"initial_mean",			4.0},
					{"initial_deviation",		dev},
					{"smoothingParameter",		0.0},
					{"backorderThresholdAMBS",  backorder_value},
					{"inventoryThresholdAMBS",	inventory_value},
					{"setupThresholdAMBS",		setup_value},
					{"isNonStationary",			false},
					{"isAMBS", 					false}
				};
				std::cout << mdp_config.Dump() << std::endl; // print

				DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
				auto policy = mdp->GetPolicy(rollout_policy);
				std::cout << rollout_policy.Dump() << std::endl; // print

				try
				{

					//Create a trainer for the mdp, with appropriate configuratoin. 
					auto dcl = dp.GetDCL(mdp, policy, dcl_config);
					//this trains the policy, and saves it to disk.
					dcl.TrainPolicy();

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

void Paper1SettingsK10() {
	auto& dp = DynaPlexProvider::Get();

	DynaPlex::VarGroup nn_training{
		{"early_stopping_patience",25},
		{"mini_batch_size", 64},
		{"max_training_epochs", 1000},
		{"train_based_on_probs", false}
	};

	DynaPlex::VarGroup nn_architecture{
		{"type","mlp"}, //mlp - multi-layer-perceptron. 
		{"hidden_layers",DynaPlex::VarGroup::Int64Vec{256,256}} //Note: Input/output layer sizes are determined by MDP. 
	};
	int64_t num_gens = 5;

	DynaPlex::VarGroup dcl_config{
		//use defaults everywhere. 
		{"N",300000},//number of samples
		{"num_gens",num_gens},//number of neural network generations.
		{"M",1000},//rollouts per action, default is 1000. 
		{"H",30 },//horizon, i.e. number of steps for each rollout.
		{"nn_architecture",nn_architecture},
		{"nn_training",nn_training},
		{"enable_sequential_halving",true},
		{"retrain_lastgen_only",false},
		{"resume_gen",3}
	};

	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10000);
	test_config.Add("periods_per_trajectory", 100);

	std::vector<double> deviationValues = { 1.0, 4.0 };
	std::vector<int64_t> prodValues = { 10 };
	std::vector<double> capValues = {  1.5, 2.5 };
	for (double dev : deviationValues) {
		for (double prods : prodValues) {
			for (double capFactor : capValues) {

				// Define rollout policy parameters
				double inventory_value;
				double backorder_value;
				int64_t setup_value = 1;
				if (capFactor == 1.5 && dev == 4.0) {
					backorder_value = 0.0;
				}
				else {
					backorder_value = 0.1;
				}

				if (dev == 1.0) {
					inventory_value = 0.8;
				}
				else {
					inventory_value = 0.9;
				}

				DynaPlex::VarGroup rollout_policy{
				{"id",					"rollout"},
				{"inventory_threshold", inventory_value},
				{"backorder_threshold", backorder_value},
				{"setup_threshold",		setup_value}
				};

				// initialize the MDP
				std::cout << "new experiment " << std::endl;
				int64_t nr_products = prods;
				int64_t cap = static_cast<int64_t>(nr_products * 4 * capFactor);
				DynaPlex::VarGroup mdp_config{
					{"id",						"lot_sizing"},
					{"penaltyCost",				9.0},
					{"holdingCost",				1.0},
					{"setupCost",				200.0},
					{"setupTime",				0},
					{"capacity",				cap},
					{"nrProducts",				nr_products},
					{"initial_mean",			4.0},
					{"initial_deviation",		dev},
					{"smoothingParameter",		0.0},
					{"backorderThresholdAMBS",  backorder_value},
					{"inventoryThresholdAMBS",	inventory_value},
					{"setupThresholdAMBS",		setup_value},
					{"isNonStationary",			false},
					{"isAMBS", 					false}
				};
				std::cout << mdp_config.Dump() << std::endl; // print

				DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
				auto policy = mdp->GetPolicy(rollout_policy);
				std::cout << rollout_policy.Dump() << std::endl; // print

				try
				{

					//Create a trainer for the mdp, with appropriate configuratoin. 
					auto dcl = dp.GetDCL(mdp, policy, dcl_config);
					//this trains the policy, and saves it to disk.
					dcl.TrainPolicy();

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

void Paper1SettingsK15() {
	auto& dp = DynaPlexProvider::Get();

	DynaPlex::VarGroup nn_training{
		{"early_stopping_patience",25},
		{"mini_batch_size", 64},
		{"max_training_epochs", 1000},
		{"train_based_on_probs", false}
	};

	DynaPlex::VarGroup nn_architecture{
		{"type","mlp"}, //mlp - multi-layer-perceptron. 
		{"hidden_layers",DynaPlex::VarGroup::Int64Vec{256,256}} //Note: Input/output layer sizes are determined by MDP. 
	};
	int64_t num_gens = 5;

	DynaPlex::VarGroup dcl_config{
		//use defaults everywhere. 
		{"N",300000},//number of samples
		{"num_gens",num_gens},//number of neural network generations.
		{"M",1000},//rollouts per action, default is 1000. 
		{"H",30 },//horizon, i.e. number of steps for each rollout.
		{"nn_architecture",nn_architecture},
		{"nn_training",nn_training},
		{"enable_sequential_halving",true},
		{"retrain_lastgen_only",false},
		{"resume_gen",0}
	};

	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10000);
	test_config.Add("periods_per_trajectory", 100);

	std::vector<double> deviationValues = { 1.0, 4.0 };
	std::vector<int64_t> prodValues = { 15 };
	std::vector<double> capValues = {  1.1, 1.5 };
	for (double dev : deviationValues) {
		for (double prods : prodValues) {
			for (double capFactor : capValues) {

				// Define rollout policy parameters
				double inventory_value;
				double backorder_value = 0.0;
				int64_t setup_value = 2;

				if (capFactor == 1.1) {
					inventory_value = 0.7;
				}
				else {
					inventory_value = 0.9;
				}

				DynaPlex::VarGroup rollout_policy{
				{"id",					"rollout"},
				{"inventory_threshold", inventory_value},
				{"backorder_threshold", backorder_value},
				{"setup_threshold",		setup_value}
				};

				// initialize the MDP
				std::cout << "new experiment " << std::endl;
				int64_t nr_products = prods;
				int64_t cap = static_cast<int64_t>(nr_products * 4 * capFactor);
				DynaPlex::VarGroup mdp_config{
					{"id",						"lot_sizing"},
					{"penaltyCost",				9.0},
					{"holdingCost",				1.0},
					{"setupCost",				200.0},
					{"setupTime",				0},
					{"capacity",				cap},
					{"nrProducts",				nr_products},
					{"initial_mean",			4.0},
					{"initial_deviation",		dev},
					{"smoothingParameter",		0.0},
					{"backorderThresholdAMBS",  backorder_value},
					{"inventoryThresholdAMBS",	inventory_value},
					{"setupThresholdAMBS",		setup_value},
					{"isNonStationary",			false},
					{"isAMBS", 					false}
				};
				std::cout << mdp_config.Dump() << std::endl; // print

				DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
				auto policy = mdp->GetPolicy(rollout_policy);
				std::cout << rollout_policy.Dump() << std::endl; // print

				try
				{

					//Create a trainer for the mdp, with appropriate configuratoin. 
					auto dcl = dp.GetDCL(mdp, policy, dcl_config);
					//this trains the policy, and saves it to disk.
					dcl.TrainPolicy();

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

void Paper1SettingsK20() {
	auto& dp = DynaPlexProvider::Get();

	DynaPlex::VarGroup nn_training{
		{"early_stopping_patience",25},
		{"mini_batch_size", 64},
		{"max_training_epochs", 1000},
		{"train_based_on_probs", false}
	};

	DynaPlex::VarGroup nn_architecture{
		{"type","mlp"}, //mlp - multi-layer-perceptron. 
		{"hidden_layers",DynaPlex::VarGroup::Int64Vec{256,256}} //Note: Input/output layer sizes are determined by MDP. 
	};
	int64_t num_gens = 5;

	DynaPlex::VarGroup dcl_config{
		//use defaults everywhere. 
		{"N",300000},//number of samples
		{"num_gens",num_gens},//number of neural network generations.
		{"M",1000},//rollouts per action, default is 1000. 
		{"H",30 },//horizon, i.e. number of steps for each rollout.
		{"nn_architecture",nn_architecture},
		{"nn_training",nn_training},
		{"enable_sequential_halving",true},
		{"retrain_lastgen_only",false},
		{"resume_gen",0}
	};

	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 10000);
	test_config.Add("periods_per_trajectory", 100);

	std::vector<double> deviationValues = { 1.0, 4.0 };
	std::vector<int64_t> prodValues = { 20 };
	std::vector<double> capValues = { 1.1, 1.5 };
	for (double dev : deviationValues) {
		for (double prods : prodValues) {
			for (double capFactor : capValues) {

				// Define rollout policy parameters
				double inventory_value;
				double backorder_value;
				int64_t setup_value = 2;

				if (dev == 1.0) {
					inventory_value = 0.8;
					backorder_value = 0.1;
				}
				else {
					inventory_value = 0.9;
					backorder_value = 0.0;
				}

				DynaPlex::VarGroup rollout_policy{
				{"id",					"rollout"},
				{"inventory_threshold", inventory_value},
				{"backorder_threshold", backorder_value},
				{"setup_threshold",		setup_value}
				};

				// initialize the MDP
				std::cout << "new experiment " << std::endl;
				int64_t nr_products = prods;
				int64_t cap = static_cast<int64_t>(nr_products * 4 * capFactor);
				DynaPlex::VarGroup mdp_config{
					{"id",						"lot_sizing"},
					{"penaltyCost",				9.0},
					{"holdingCost",				1.0},
					{"setupCost",				200.0},
					{"setupTime",				0},
					{"capacity",				cap},
					{"nrProducts",				nr_products},
					{"initial_mean",			4.0},
					{"initial_deviation",		dev},
					{"smoothingParameter",		0.0},
					{"backorderThresholdAMBS",  backorder_value},
					{"inventoryThresholdAMBS",	inventory_value},
					{"setupThresholdAMBS",		setup_value},
					{"isNonStationary",			false},
					{"isAMBS", 					false}
				};
				std::cout << mdp_config.Dump() << std::endl; // print

				DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
				auto policy = mdp->GetPolicy(rollout_policy);
				std::cout << rollout_policy.Dump() << std::endl; // print

				try
				{

					//Create a trainer for the mdp, with appropriate configuratoin. 
					auto dcl = dp.GetDCL(mdp, policy, dcl_config);
					//this trains the policy, and saves it to disk.
					dcl.TrainPolicy();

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
		{"setupCost",				200.0},
		{"setupTime",				0},
		{"capacity",				22},
		{"nrProducts",				5},
		{"discount_factor",			1.0},
		{"initial_mean",			4.0},
		{"initial_deviation",		1.0},
		{"smoothingParameter",		0.0},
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

	/*
	for (auto& vargroup : trace)
	{
		std::cout << vargroup.Dump(1) << std::endl;
	}
	*/
	/*
	DynaPlex::VarGroup test_config;
	test_config.Add("number_of_trajectories", 100);

	auto heuristic_policy = mdp->GetPolicy(super_lite_policy_config);

	// Create the results
	auto comparer = dp.GetPolicyComparer(mdp, test_config);
	DynaPlex::VarGroup PolicyResults = comparer.Assess(heuristic_policy);
	*/
}

void GetDemandSamples() {
	auto& dp = DynaPlexProvider::Get();
	auto& system = dp.System();
	std::vector<double> deviationValues = { 1.0, 2.0, 3.0};
	std::vector<double> alphaValues = { 0.0, 0.025, 0.05, 0.075, 0.1};
	std::vector<double> capValues = { 1.5, 2.5, 3.5};
	std::vector<int64_t> nrProducts = { 5 , 10, 15};
	int64_t expnr = 0;
	for (double dev : deviationValues) {
		for (double alphaSmoothing : alphaValues) {
			for (double capFactor : capValues) {
				for (int64_t prod : nrProducts) {
					std::cout << "new experiment " << std::to_string(expnr + 1) << std::endl;
					
					int64_t cap = static_cast<int64_t>(prod * 2 * capFactor);
					DynaPlex::VarGroup mdp_config{
						{"id",						"lot_sizing"},
						{"penaltyCost",				9.0},
						{"holdingCost",				1.0},
						{"setupCost",				100.0},
						{"setupTime",				1},
						{"capacity",				cap},
						{"nrProducts",				prod},
						{"initial_mean",			2.0},
						{"initial_deviation",		dev},
						{"smoothingParameter",		alphaSmoothing},
						// DCL parameters
						{"backorderThresholdAMBS",	0.0},
						{"inventoryThresholdAMBS",	0.8},
						{"setupThresholdAMBS",		2},
						{"isNonStationary",			true},
						{"isAMBS", 					false}

					};
					DynaPlex::MDP mdp = dp.GetMDP(mdp_config);

					auto policy = mdp->GetPolicy("random");

					int64_t nrTrajectories = 10000;
					VarGroup kpis{};
					for (int64_t run = 0; run < nrTrajectories; run++) {
						if (run == 2500 or run == 5000 or run == 7500) {
							std::cout << "run " << std::to_string(run) << std::endl;
						}

						DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
						std::int64_t rng_seed = run;
						using underlying_mdp = DynaPlex::Models::lot_sizing::MDP;
						Trajectory trajectory{};
						trajectory.RNGProvider.SeedEventStreams(true, rng_seed);
						mdp->InitiateState({ &trajectory, 1 });
						bool final_reached = false;

						std::vector<int64_t> total_period_demand;

						while (!final_reached) {
							auto& cat = trajectory.Category;
							auto& state = DynaPlex::RetrieveState<underlying_mdp::State>(trajectory.GetState());
							int64_t demand_total = 0;
							if (cat.IsAwaitEvent()) {
								mdp->IncorporateEvent({ &trajectory, 1 });
								for (int i = 0; i < prod; i++) {
									demand_total += trajectory.LastEvent[i];
								}
								total_period_demand.push_back(demand_total);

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
						std::string totalString = "demand_samples" + std::to_string(run);

						kpis.Add(totalString, total_period_demand);
					}
					std::string filejson = "demandsamples_" + std::to_string(prod) + "_" + std::to_string(static_cast<int>(alphaSmoothing * 100)) + "_" + std::to_string(cap) + "_" + std::to_string(static_cast<int>(dev)) + ".json";
					auto filename = dp.System().filepath("lot_sizing", "DemandProcess", filejson);
					kpis.SaveToFile(filename);
					expnr++;
				}
			}
		}
	}
}

void GetPolicyKPIs() {
	auto& dp = DynaPlexProvider::Get();
	auto& system = dp.System();
	// adjust bestGenVector for DCL
	std::vector<int64_t> bestGenVector = { 5, 5, 4, 5, 4, 4, 4, 5, 3, 5, 5, 5 };
	std::vector<double> rolloutInv = { 0.9, 0.9, 0.9, 0.8, 0.8, 0.8, 0.9, 0.9, 0.9, 0.8, 0.8, 0.7 };
	std::vector<int64_t> rolloutSetup = { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
	std::vector<double> rolloutBO = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
	std::vector<int64_t> AMBSsetup = {1, 1, 1, 2, 2, 2, 1, 1, 1, 2, 2, 2};
	std::vector<double> AMBSinventory = {0.9, 0.9, 0.9, 0.8, 0.8, 0.8, 0.9, 0.9, 0.9, 0.8, 0.8, 0.8 };
	std::vector<double> AMBSBO = {0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1};
	std::vector<double> deviationValues = { 1.0, 2.0 };
	std::vector<double> alphaValues = { 0.0, 0.025, 0.05 };
	std::vector<double> capValues = { 1.5, 2.5 };
	int64_t expnr = 0;
	for (double dev : deviationValues) {
		for (double alphaSmoothing : alphaValues) {
			for (double capFactor : capValues) {
				
				std::cout << "new experiment " <<std::to_string(expnr + 1) << std::endl;
				int64_t nr_products = 5;
				int64_t cap = static_cast<int64_t>(nr_products * 2 * capFactor);
				// Define rollout policy parameters
				double inventory_value;
				double backorder_value = 0.0;
				int64_t setup_value = 1;

				if (capFactor == 1.5) {
					inventory_value = 0.9;
				}
				else if (dev == 2.0 && alphaSmoothing == 0.05) {
					inventory_value = 0.7;
				}
				else {
					inventory_value = 0.8;
				}

				DynaPlex::VarGroup mdp_config{
					{"id",						"lot_sizing"},
					{"penaltyCost",				9.0},
					{"holdingCost",				1.0},
					{"setupCost",				100.0},
					{"setupTime",				1},
					{"capacity",				cap},
					{"nrProducts",				nr_products},
					{"initial_mean",			2.0},
					{"initial_deviation",		dev},
					{"smoothingParameter",		alphaSmoothing},
					// DCL + Rollout Parameters 
					/*
					{"backorderThresholdAMBS",	backorder_value},
					{"inventoryThresholdAMBS",	inventory_value},
					{"setupThresholdAMBS",		setup_value},
					{"isNonStationary",			true},
					{"isAMBS", 					false}
					*/
					// AMBS Parameters
					{"backorderThresholdAMBS",	AMBSBO[expnr]},
					{"inventoryThresholdAMBS",	AMBSinventory[expnr]},
					{"setupThresholdAMBS",		AMBSsetup[expnr]},
					{"isNonStationary",			true},
					{"isAMBS", 					true}
					
				};
				DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
				// AMBS policy
				
				DynaPlex::VarGroup policy_config{
									{"id",					"ambs"},
									{"inventory_threshold", AMBSinventory[expnr]},
									{"backorder_threshold", AMBSBO[expnr]},
									{"setup_threshold",		AMBSsetup[expnr]}
				};

				auto policy = mdp->GetPolicy(policy_config);

				

				// Rollout policy
				/*
				DynaPlex::VarGroup policy_config{
									{"id",					"rollout"},
									{"inventory_threshold", inventory_value},
									{"backorder_threshold", backorder_value},
									{"setup_threshold",		setup_value}
				};

				auto policy = mdp->GetPolicy(policy_config);
				*/
				// get DCL policy
				/*
				DynaPlex::VarGroup policy_config{
									{"id",					"rollout"},
									{"inventory_threshold", inventory_value},
									{"backorder_threshold", backorder_value},
									{"setup_threshold",		setup_value}
				};
				auto dclpolicy = mdp->GetPolicy(policy_config);
				
				DynaPlex::VarGroup nn_training{
					{"early_stopping_patience",25},
					{"mini_batch_size", 64},
					{"max_training_epochs", 1000},
					{"train_based_on_probs", false}
				};

				DynaPlex::VarGroup nn_architecture{
					{"type","mlp"}, //mlp - multi-layer-perceptron. 
					{"hidden_layers",DynaPlex::VarGroup::Int64Vec{128,128}} //Note: Input/output layer sizes are determined by MDP. 
				};
				int64_t num_gens = 5;

				DynaPlex::VarGroup dcl_config{
					//use defaults everywhere. 
					{"N",150000},//number of samples
					{"num_gens",num_gens},//number of neural network generations.
					{"M",1000},//rollouts per action, default is 1000. 
					{"H",30 },//horizon, i.e. number of steps for each rollout.
					{"nn_architecture",nn_architecture},
					{"nn_training",nn_training},
					{"enable_sequential_halving",true},
					{"retrain_lastgen_only",false},
					{"resume_gen",0}
				};

				auto dcl = dp.GetDCL(mdp, dclpolicy, dcl_config);
				//this trains the policy, and saves it to disk.
				//using a dcl instance that has same parameterization (i.e. same config, same mdp), we may recover the trained polciies.

				//This gets the policy that was trained last:
				//auto policy = dcl.GetPolicy();
				//This gets policy with specific index:
				auto policy = dcl.GetPolicy(bestGenVector[expnr]);

				*/
				int64_t nrTrajectories = 10000;
				VarGroup kpis{};
				for (int64_t run = 0; run < nrTrajectories; run++) {
					if (run % 100 == 0) {
						std::cout << "run " << std::to_string(run) << std::endl;
					}
					
					DynaPlex::MDP mdp = dp.GetMDP(mdp_config);
					std::int64_t rng_seed = run;
					using underlying_mdp = DynaPlex::Models::lot_sizing::MDP;
					Trajectory trajectory{};
					trajectory.RNGProvider.SeedEventStreams(true, rng_seed);
					mdp->InitiateState({ &trajectory, 1 });
					bool final_reached = false;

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
				std::string filejson = "ambs_" + std::to_string(nr_products) + "_" + std::to_string(static_cast<int>(alphaSmoothing * 100)) + "_" + std::to_string(cap) + "_" + std::to_string(static_cast<int>(dev)) + ".json";
				auto filename = dp.System().filepath("lot_sizing", "Evaluation", filejson);
				kpis.SaveToFile(filename);
				expnr++;
			}
		}
	}
}

int main() {

	GetPolicyKPIs();
	return 0;
	
}

