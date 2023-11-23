#include <gtest/gtest.h>
#include "testutils.h" // for ExecuteTest
#include "dynaplex/dynaplexprovider.h"

namespace DynaPlex::Tests {
	TEST(lot_sizing, mdp_config_0_random) {
		//Note: models/model_name/mdp_config_name is valid json config file for mdp "model_name". 
		std::string model_name = "lot_sizing"; // this should match the id and namespace name discussed earlier
		std::string mdp_config_name = "mdp_config_0.json";
		Tester tester{};
		tester.NumParallelTests = 12;
		tester.ExecuteTest(model_name, mdp_config_name);
	}

	
}