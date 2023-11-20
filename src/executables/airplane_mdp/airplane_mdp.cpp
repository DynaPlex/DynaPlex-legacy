#include <iostream>
#include "dynaplex/dynaplexprovider.h"
using namespace DynaPlex;
int main() {
    auto& dp = DynaPlexProvider::Get();
    std::string model_name = "airplane";
    std::string mdp_config_name = "mdp_config_0.json";

    // Get path to IO_Dynaplex
    std::string file_path = dp.System().filepath("mdp_config_examples", model_name, mdp_config_name);
    auto mdp_vars_from_json = DynaPlex::VarGroup::LoadFromFile(file_path);
    auto mdp = dp.GetMDP(mdp_vars_from_json);

    // for illustration a different mdp
    DynaPlex::MDP different_mdp = dp.GetMDP(mdp_vars_from_json);

    // input the rule based policy here if you have defined it before
    auto policy = mdp->GetPolicy("rule_based");

    // Set several DCL parameters
    DynaPlex::VarGroup nn_training{
        {"early_stopping_patience", 10}
    };
    DynaPlex::VarGroup nn_architecture{
        {"type", "mlp"},
        {"hidden_layers", DynaPlex::VarGroup::Int64Vec{64,64}}
    };
    int64_t num_gens = 2;
    DynaPlex::VarGroup dcl_config{
        // just for illustration
        {"N", 100},
        {"num_gens", num_gens},
        {"M", 1000},
        {"nn_architecture", nn_architecture},
        {"nn_training", nn_training},
        {"retrain_lastgen_only", false}
    };

    try
    {
        //  Create a trainer for the MDP with appropriate configurations
        auto dcl = dp.GetDCL(mdp, dcl_config, policy);
        // trains policy and saves to disk
        dcl.TrainPolicy();
        //return 0;

        auto policies = dcl.GetPolicies();

        // compare the trained policies
        auto comparer = dp.GetPolicyComparer(mdp);
        auto comparison = comparer.Compare(policies);
        for (auto& VarGroup : comparison)
        {
            std::cout << VarGroup.Dump() << std::endl;
        }

        // to save at a custom location
        auto last_policy = dcl.GetPolicy();
        // file path without file extension
        auto path = dp.System().filepath("dcl", "airplane_mdp", "airplane_mdp_policy_gen" + num_gens);

        //saves two files, one .json file with the architecture (e.g. trained_lost_sales_policy.json),
        //and another file with neural network weights (.pth):
        dp.SavePolicy(last_policy, path);
        //This loads the policy again from the same path, automatically adding the right extensions:
        auto policy = dp.LoadPolicy(mdp, path);

        //Even possible to load the policy trained for one MDP, and make it applicable to another mdp:
        //this however only works if the two policies have consistent input and output dimensions, i.e.
        //same number of valid actions and same number of features.
        auto different_policy = dp.LoadPolicy(different_mdp, path);
    }
    catch (const std::exception& e)
    {
        std::cout << "exception: " << e.what() << std::endl;
    }
    return 0;
}
