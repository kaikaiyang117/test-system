
// Generated from backend/grammar/TestFlowDSL.g4 by ANTLR 4.10.1


#include "TestFlowDSLVisitor.h"

#include "TestFlowDSLParser.h"


using namespace antlrcpp;
using namespace thesis_dsl;

using namespace antlr4;

namespace {

struct TestFlowDSLParserStaticData final {
  TestFlowDSLParserStaticData(std::vector<std::string> ruleNames,
                        std::vector<std::string> literalNames,
                        std::vector<std::string> symbolicNames)
      : ruleNames(std::move(ruleNames)), literalNames(std::move(literalNames)),
        symbolicNames(std::move(symbolicNames)),
        vocabulary(this->literalNames, this->symbolicNames) {}

  TestFlowDSLParserStaticData(const TestFlowDSLParserStaticData&) = delete;
  TestFlowDSLParserStaticData(TestFlowDSLParserStaticData&&) = delete;
  TestFlowDSLParserStaticData& operator=(const TestFlowDSLParserStaticData&) = delete;
  TestFlowDSLParserStaticData& operator=(TestFlowDSLParserStaticData&&) = delete;

  std::vector<antlr4::dfa::DFA> decisionToDFA;
  antlr4::atn::PredictionContextCache sharedContextCache;
  const std::vector<std::string> ruleNames;
  const std::vector<std::string> literalNames;
  const std::vector<std::string> symbolicNames;
  const antlr4::dfa::Vocabulary vocabulary;
  antlr4::atn::SerializedATNView serializedATN;
  std::unique_ptr<antlr4::atn::ATN> atn;
};

std::once_flag testflowdslParserOnceFlag;
TestFlowDSLParserStaticData *testflowdslParserStaticData = nullptr;

void testflowdslParserInitialize() {
  assert(testflowdslParserStaticData == nullptr);
  auto staticData = std::make_unique<TestFlowDSLParserStaticData>(
    std::vector<std::string>{
      "script", "caseHeader", "topElement", "roleDecl", "paramDecl", "setupBlock", 
      "phaseBlock", "cleanupBlock", "phaseClause", "phaseElement", "subscribeDecl", 
      "subscribeTargets", "subClause", "whenDecl", "flowStmt", "retrieveAssignStmt", 
      "taskBlock", "taskClause", "nodeTarget", "nodeRef", "localOp", "waitStmt", 
      "assertStmt", "assertClause", "parallelBlock", "parallelClause", "ifBlock", 
      "elseClause", "optionalBlock", "conditionExpr", "atomicCondition", 
      "exprOperand", "compareOp", "stepId", "pathExpr", "durationVal", "scalarNumber", 
      "jsonObject", "jsonPair", "jsonKey", "jsonValue", "jsonArray", "literalValue"
    },
    std::vector<std::string>{
      "", "'case'", "'role'", "'param'", "'setup'", "'phase'", "'cleanup'", 
      "'budget'", "'target'", "'host'", "'subscribe'", "'from'", "'period'", 
      "'start'", "'before'", "'duration'", "'setup_budget'", "'until'", 
      "'when'", "'delay'", "'retrieve'", "'task'", "'on'", "'window'", "'after'", 
      "'sync'", "'item'", "'exec'", "'with'", "'guard'", "'wait'", "'timeout'", 
      "'assert'", "'within'", "'hold'", "'observe'", "'parallel'", "'if'", 
      "'else'", "'optional'", "'abs_diff'", "'contains'", "'true'", "'false'", 
      "'null'", "'&&'", "'||'", "'=='", "'!='", "'>='", "'<='", "'='", "'>'", 
      "'<'", "'{'", "'}'", "'['", "']'", "'('", "')'", "','", "':'", "';'"
    },
    std::vector<std::string>{
      "", "CASE_KW", "ROLE_KW", "PARAM_KW", "SETUP_KW", "PHASE_KW", "CLEANUP_KW", 
      "BUDGET_KW", "TARGET_KW", "HOST_KW", "SUBSCRIBE_KW", "FROM_KW", "PERIOD_KW", 
      "START_KW", "BEFORE_KW", "DURATION_KW", "SETUP_BUDGET_KW", "UNTIL_KW", 
      "WHEN_KW", "DELAY_KW", "RETRIEVE_KW", "TASK_KW", "ON_KW", "WINDOW_KW", 
      "AFTER_KW", "SYNC_KW", "ITEM_KW", "EXEC_KW", "WITH_KW", "GUARD_KW", 
      "WAIT_KW", "TIMEOUT_KW", "ASSERT_KW", "WITHIN_KW", "HOLD_KW", "OBSERVE_KW", 
      "PARALLEL_KW", "IF_KW", "ELSE_KW", "OPTIONAL_KW", "ABS_DIFF_KW", "CONTAINS_KW", 
      "TRUE_KW", "FALSE_KW", "NULL_KW", "AND", "OR", "EQEQ", "NEQ", "GTE", 
      "LTE", "EQ", "GT", "LT", "LBRACE", "RBRACE", "LBRACKET", "RBRACKET", 
      "LPAREN", "RPAREN", "COMMA", "COLON", "SEMI", "RESOURCE_PATH", "PARAM_DURATION_LIT", 
      "PARAM_REF", "DURATION_LIT", "FLOAT", "INTEGER", "STRING", "IDENT", 
      "WS", "DASH_COMMENT", "HASH_COMMENT", "SLASH_COMMENT", "BLOCK_COMMENT"
    }
  );
  static const int32_t serializedATNSegment[] = {
  	4,1,75,652,2,0,7,0,2,1,7,1,2,2,7,2,2,3,7,3,2,4,7,4,2,5,7,5,2,6,7,6,2,
  	7,7,7,2,8,7,8,2,9,7,9,2,10,7,10,2,11,7,11,2,12,7,12,2,13,7,13,2,14,7,
  	14,2,15,7,15,2,16,7,16,2,17,7,17,2,18,7,18,2,19,7,19,2,20,7,20,2,21,7,
  	21,2,22,7,22,2,23,7,23,2,24,7,24,2,25,7,25,2,26,7,26,2,27,7,27,2,28,7,
  	28,2,29,7,29,2,30,7,30,2,31,7,31,2,32,7,32,2,33,7,33,2,34,7,34,2,35,7,
  	35,2,36,7,36,2,37,7,37,2,38,7,38,2,39,7,39,2,40,7,40,2,41,7,41,2,42,7,
  	42,1,0,3,0,88,8,0,1,0,5,0,91,8,0,10,0,12,0,94,9,0,1,0,1,0,1,1,1,1,1,1,
  	3,1,101,8,1,1,2,1,2,1,2,1,2,1,2,1,2,3,2,109,8,2,1,3,1,3,1,3,1,3,1,3,3,
  	3,116,8,3,1,3,3,3,119,8,3,1,4,1,4,1,4,1,4,1,4,3,4,126,8,4,1,4,3,4,129,
  	8,4,1,5,1,5,1,5,3,5,134,8,5,1,5,5,5,137,8,5,10,5,12,5,140,9,5,3,5,142,
  	8,5,1,5,1,5,5,5,146,8,5,10,5,12,5,149,9,5,1,5,1,5,1,6,1,6,1,6,1,6,3,6,
  	157,8,6,1,6,5,6,160,8,6,10,6,12,6,163,9,6,3,6,165,8,6,1,6,1,6,5,6,169,
  	8,6,10,6,12,6,172,9,6,1,6,1,6,1,7,1,7,1,7,3,7,179,8,7,1,7,5,7,182,8,7,
  	10,7,12,7,185,9,7,3,7,187,8,7,1,7,1,7,5,7,191,8,7,10,7,12,7,194,9,7,1,
  	7,1,7,1,8,1,8,1,8,1,8,3,8,202,8,8,1,9,1,9,1,9,3,9,207,8,9,1,10,1,10,3,
  	10,211,8,10,1,10,1,10,1,10,1,10,3,10,217,8,10,1,10,5,10,220,8,10,10,10,
  	12,10,223,9,10,3,10,225,8,10,1,10,3,10,228,8,10,1,11,1,11,1,11,3,11,233,
  	8,11,1,11,5,11,236,8,11,10,11,12,11,239,9,11,1,11,3,11,242,8,11,1,11,
  	1,11,1,11,3,11,247,8,11,1,12,1,12,1,12,1,12,1,12,1,12,1,12,1,12,1,12,
  	1,12,1,12,1,12,1,12,1,12,1,12,1,12,1,12,1,12,1,12,3,12,268,8,12,1,12,
  	1,12,1,12,1,12,1,12,3,12,275,8,12,1,13,1,13,3,13,279,8,13,1,13,1,13,1,
  	13,1,13,3,13,285,8,13,1,13,1,13,3,13,289,8,13,1,13,1,13,4,13,293,8,13,
  	11,13,12,13,294,1,13,1,13,1,14,1,14,1,14,1,14,1,14,1,14,1,14,3,14,306,
  	8,14,1,15,1,15,1,15,1,15,1,15,3,15,313,8,15,1,16,1,16,3,16,317,8,16,1,
  	16,1,16,1,16,1,16,3,16,323,8,16,1,16,5,16,326,8,16,10,16,12,16,329,9,
  	16,3,16,331,8,16,1,16,1,16,4,16,335,8,16,11,16,12,16,336,1,16,1,16,1,
  	17,1,17,1,17,1,17,1,17,1,17,1,17,1,17,3,17,349,8,17,1,17,1,17,1,17,1,
  	17,1,17,3,17,356,8,17,1,18,1,18,1,18,1,18,5,18,362,8,18,10,18,12,18,365,
  	9,18,1,18,1,18,1,18,3,18,370,8,18,1,19,1,19,1,20,1,20,1,20,1,20,3,20,
  	378,8,20,1,20,3,20,381,8,20,1,20,1,20,1,20,1,20,1,20,3,20,388,8,20,1,
  	20,3,20,391,8,20,1,20,1,20,1,20,3,20,396,8,20,3,20,398,8,20,1,21,1,21,
  	3,21,402,8,21,1,21,1,21,3,21,406,8,21,1,21,1,21,3,21,410,8,21,1,21,1,
  	21,1,21,1,21,3,21,416,8,21,1,21,1,21,3,21,420,8,21,1,21,3,21,423,8,21,
  	3,21,425,8,21,1,22,1,22,3,22,429,8,22,1,22,1,22,1,22,1,22,1,22,3,22,436,
  	8,22,1,22,5,22,439,8,22,10,22,12,22,442,9,22,3,22,444,8,22,1,22,3,22,
  	447,8,22,1,23,1,23,1,23,1,23,1,23,1,23,1,23,1,23,1,23,1,23,3,23,459,8,
  	23,1,24,1,24,3,24,463,8,24,1,24,3,24,466,8,24,1,24,1,24,3,24,470,8,24,
  	1,24,5,24,473,8,24,10,24,12,24,476,9,24,3,24,478,8,24,1,24,1,24,4,24,
  	482,8,24,11,24,12,24,483,1,24,1,24,1,25,1,25,1,25,1,25,1,25,1,25,1,25,
  	1,25,1,25,1,25,1,25,3,25,499,8,25,1,25,1,25,3,25,503,8,25,1,26,1,26,3,
  	26,507,8,26,1,26,1,26,1,26,1,26,1,26,5,26,514,8,26,10,26,12,26,517,9,
  	26,1,26,1,26,3,26,521,8,26,1,27,1,27,1,27,5,27,526,8,27,10,27,12,27,529,
  	9,27,1,27,1,27,1,27,3,27,534,8,27,1,28,1,28,3,28,538,8,28,1,28,1,28,1,
  	28,4,28,543,8,28,11,28,12,28,544,1,28,1,28,1,29,1,29,1,29,1,29,1,29,1,
  	29,3,29,555,8,29,1,29,1,29,1,29,1,29,1,29,1,29,5,29,563,8,29,10,29,12,
  	29,566,9,29,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,
  	30,1,30,3,30,581,8,30,1,31,1,31,3,31,585,8,31,1,32,1,32,1,33,1,33,1,34,
  	1,34,1,35,1,35,1,36,1,36,1,37,1,37,1,37,1,37,5,37,601,8,37,10,37,12,37,
  	604,9,37,1,37,3,37,607,8,37,3,37,609,8,37,1,37,1,37,1,38,1,38,1,38,1,
  	38,1,39,1,39,1,40,1,40,1,40,1,40,1,40,1,40,1,40,1,40,1,40,1,40,1,40,1,
  	40,1,40,3,40,632,8,40,1,41,1,41,1,41,1,41,5,41,638,8,41,10,41,12,41,641,
  	9,41,1,41,3,41,644,8,41,3,41,646,8,41,1,41,1,41,1,42,1,42,1,42,0,1,58,
  	43,0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30,32,34,36,38,40,42,44,46,
  	48,50,52,54,56,58,60,62,64,66,68,70,72,74,76,78,80,82,84,0,8,2,0,2,2,
  	9,9,2,0,65,65,69,70,2,0,41,41,47,53,2,0,63,63,65,65,3,0,64,66,68,68,70,
  	70,3,0,65,65,67,68,70,70,2,0,1,41,69,70,2,0,42,44,64,70,732,0,87,1,0,
  	0,0,2,97,1,0,0,0,4,108,1,0,0,0,6,110,1,0,0,0,8,120,1,0,0,0,10,130,1,0,
  	0,0,12,152,1,0,0,0,14,175,1,0,0,0,16,201,1,0,0,0,18,206,1,0,0,0,20,208,
  	1,0,0,0,22,246,1,0,0,0,24,274,1,0,0,0,26,276,1,0,0,0,28,305,1,0,0,0,30,
  	307,1,0,0,0,32,314,1,0,0,0,34,355,1,0,0,0,36,369,1,0,0,0,38,371,1,0,0,
  	0,40,397,1,0,0,0,42,424,1,0,0,0,44,426,1,0,0,0,46,458,1,0,0,0,48,460,
  	1,0,0,0,50,502,1,0,0,0,52,504,1,0,0,0,54,533,1,0,0,0,56,535,1,0,0,0,58,
  	554,1,0,0,0,60,580,1,0,0,0,62,584,1,0,0,0,64,586,1,0,0,0,66,588,1,0,0,
  	0,68,590,1,0,0,0,70,592,1,0,0,0,72,594,1,0,0,0,74,596,1,0,0,0,76,612,
  	1,0,0,0,78,616,1,0,0,0,80,631,1,0,0,0,82,633,1,0,0,0,84,649,1,0,0,0,86,
  	88,3,2,1,0,87,86,1,0,0,0,87,88,1,0,0,0,88,92,1,0,0,0,89,91,3,4,2,0,90,
  	89,1,0,0,0,91,94,1,0,0,0,92,90,1,0,0,0,92,93,1,0,0,0,93,95,1,0,0,0,94,
  	92,1,0,0,0,95,96,5,0,0,1,96,1,1,0,0,0,97,98,5,1,0,0,98,100,5,69,0,0,99,
  	101,5,62,0,0,100,99,1,0,0,0,100,101,1,0,0,0,101,3,1,0,0,0,102,109,3,6,
  	3,0,103,109,3,8,4,0,104,109,3,20,10,0,105,109,3,10,5,0,106,109,3,12,6,
  	0,107,109,3,14,7,0,108,102,1,0,0,0,108,103,1,0,0,0,108,104,1,0,0,0,108,
  	105,1,0,0,0,108,106,1,0,0,0,108,107,1,0,0,0,109,5,1,0,0,0,110,111,5,2,
  	0,0,111,112,5,70,0,0,112,115,5,51,0,0,113,116,5,69,0,0,114,116,3,82,41,
  	0,115,113,1,0,0,0,115,114,1,0,0,0,116,118,1,0,0,0,117,119,5,62,0,0,118,
  	117,1,0,0,0,118,119,1,0,0,0,119,7,1,0,0,0,120,121,5,3,0,0,121,122,5,70,
  	0,0,122,125,5,51,0,0,123,126,3,84,42,0,124,126,3,82,41,0,125,123,1,0,
  	0,0,125,124,1,0,0,0,126,128,1,0,0,0,127,129,5,62,0,0,128,127,1,0,0,0,
  	128,129,1,0,0,0,129,9,1,0,0,0,130,141,5,4,0,0,131,138,3,16,8,0,132,134,
  	5,60,0,0,133,132,1,0,0,0,133,134,1,0,0,0,134,135,1,0,0,0,135,137,3,16,
  	8,0,136,133,1,0,0,0,137,140,1,0,0,0,138,136,1,0,0,0,138,139,1,0,0,0,139,
  	142,1,0,0,0,140,138,1,0,0,0,141,131,1,0,0,0,141,142,1,0,0,0,142,143,1,
  	0,0,0,143,147,5,54,0,0,144,146,3,18,9,0,145,144,1,0,0,0,146,149,1,0,0,
  	0,147,145,1,0,0,0,147,148,1,0,0,0,148,150,1,0,0,0,149,147,1,0,0,0,150,
  	151,5,55,0,0,151,11,1,0,0,0,152,153,5,5,0,0,153,164,5,69,0,0,154,161,
  	3,16,8,0,155,157,5,60,0,0,156,155,1,0,0,0,156,157,1,0,0,0,157,158,1,0,
  	0,0,158,160,3,16,8,0,159,156,1,0,0,0,160,163,1,0,0,0,161,159,1,0,0,0,
  	161,162,1,0,0,0,162,165,1,0,0,0,163,161,1,0,0,0,164,154,1,0,0,0,164,165,
  	1,0,0,0,165,166,1,0,0,0,166,170,5,54,0,0,167,169,3,18,9,0,168,167,1,0,
  	0,0,169,172,1,0,0,0,170,168,1,0,0,0,170,171,1,0,0,0,171,173,1,0,0,0,172,
  	170,1,0,0,0,173,174,5,55,0,0,174,13,1,0,0,0,175,186,5,6,0,0,176,183,3,
  	16,8,0,177,179,5,60,0,0,178,177,1,0,0,0,178,179,1,0,0,0,179,180,1,0,0,
  	0,180,182,3,16,8,0,181,178,1,0,0,0,182,185,1,0,0,0,183,181,1,0,0,0,183,
  	184,1,0,0,0,184,187,1,0,0,0,185,183,1,0,0,0,186,176,1,0,0,0,186,187,1,
  	0,0,0,187,188,1,0,0,0,188,192,5,54,0,0,189,191,3,18,9,0,190,189,1,0,0,
  	0,191,194,1,0,0,0,192,190,1,0,0,0,192,193,1,0,0,0,193,195,1,0,0,0,194,
  	192,1,0,0,0,195,196,5,55,0,0,196,15,1,0,0,0,197,198,5,7,0,0,198,202,3,
  	70,35,0,199,200,5,8,0,0,200,202,7,0,0,0,201,197,1,0,0,0,201,199,1,0,0,
  	0,202,17,1,0,0,0,203,207,3,20,10,0,204,207,3,26,13,0,205,207,3,28,14,
  	0,206,203,1,0,0,0,206,204,1,0,0,0,206,205,1,0,0,0,207,19,1,0,0,0,208,
  	210,5,10,0,0,209,211,3,66,33,0,210,209,1,0,0,0,210,211,1,0,0,0,211,212,
  	1,0,0,0,212,213,5,11,0,0,213,224,3,22,11,0,214,221,3,24,12,0,215,217,
  	5,60,0,0,216,215,1,0,0,0,216,217,1,0,0,0,217,218,1,0,0,0,218,220,3,24,
  	12,0,219,216,1,0,0,0,220,223,1,0,0,0,221,219,1,0,0,0,221,222,1,0,0,0,
  	222,225,1,0,0,0,223,221,1,0,0,0,224,214,1,0,0,0,224,225,1,0,0,0,225,227,
  	1,0,0,0,226,228,5,62,0,0,227,226,1,0,0,0,227,228,1,0,0,0,228,21,1,0,0,
  	0,229,230,5,54,0,0,230,237,3,68,34,0,231,233,5,60,0,0,232,231,1,0,0,0,
  	232,233,1,0,0,0,233,234,1,0,0,0,234,236,3,68,34,0,235,232,1,0,0,0,236,
  	239,1,0,0,0,237,235,1,0,0,0,237,238,1,0,0,0,238,241,1,0,0,0,239,237,1,
  	0,0,0,240,242,5,60,0,0,241,240,1,0,0,0,241,242,1,0,0,0,242,243,1,0,0,
  	0,243,244,5,55,0,0,244,247,1,0,0,0,245,247,3,68,34,0,246,229,1,0,0,0,
  	246,245,1,0,0,0,247,23,1,0,0,0,248,249,5,12,0,0,249,275,3,70,35,0,250,
  	251,5,13,0,0,251,252,3,70,35,0,252,253,5,14,0,0,253,254,3,66,33,0,254,
  	275,1,0,0,0,255,256,5,15,0,0,256,275,3,70,35,0,257,258,5,16,0,0,258,275,
  	3,70,35,0,259,260,5,23,0,0,260,261,5,56,0,0,261,262,3,70,35,0,262,263,
  	5,60,0,0,263,264,3,70,35,0,264,267,5,57,0,0,265,266,5,24,0,0,266,268,
  	3,66,33,0,267,265,1,0,0,0,267,268,1,0,0,0,268,275,1,0,0,0,269,270,5,17,
  	0,0,270,271,5,58,0,0,271,272,3,58,29,0,272,273,5,59,0,0,273,275,1,0,0,
  	0,274,248,1,0,0,0,274,250,1,0,0,0,274,255,1,0,0,0,274,257,1,0,0,0,274,
  	259,1,0,0,0,274,269,1,0,0,0,275,25,1,0,0,0,276,278,5,18,0,0,277,279,3,
  	66,33,0,278,277,1,0,0,0,278,279,1,0,0,0,279,280,1,0,0,0,280,281,5,58,
  	0,0,281,282,3,58,29,0,282,288,5,59,0,0,283,285,5,60,0,0,284,283,1,0,0,
  	0,284,285,1,0,0,0,285,286,1,0,0,0,286,287,5,19,0,0,287,289,3,70,35,0,
  	288,284,1,0,0,0,288,289,1,0,0,0,289,290,1,0,0,0,290,292,5,54,0,0,291,
  	293,3,28,14,0,292,291,1,0,0,0,293,294,1,0,0,0,294,292,1,0,0,0,294,295,
  	1,0,0,0,295,296,1,0,0,0,296,297,5,55,0,0,297,27,1,0,0,0,298,306,3,30,
  	15,0,299,306,3,32,16,0,300,306,3,44,22,0,301,306,3,42,21,0,302,306,3,
  	48,24,0,303,306,3,52,26,0,304,306,3,56,28,0,305,298,1,0,0,0,305,299,1,
  	0,0,0,305,300,1,0,0,0,305,301,1,0,0,0,305,302,1,0,0,0,305,303,1,0,0,0,
  	305,304,1,0,0,0,306,29,1,0,0,0,307,308,5,70,0,0,308,309,5,51,0,0,309,
  	310,5,20,0,0,310,312,3,68,34,0,311,313,5,62,0,0,312,311,1,0,0,0,312,313,
  	1,0,0,0,313,31,1,0,0,0,314,316,5,21,0,0,315,317,3,66,33,0,316,315,1,0,
  	0,0,316,317,1,0,0,0,317,318,1,0,0,0,318,319,5,22,0,0,319,330,3,36,18,
  	0,320,327,3,34,17,0,321,323,5,60,0,0,322,321,1,0,0,0,322,323,1,0,0,0,
  	323,324,1,0,0,0,324,326,3,34,17,0,325,322,1,0,0,0,326,329,1,0,0,0,327,
  	325,1,0,0,0,327,328,1,0,0,0,328,331,1,0,0,0,329,327,1,0,0,0,330,320,1,
  	0,0,0,330,331,1,0,0,0,331,332,1,0,0,0,332,334,5,54,0,0,333,335,3,40,20,
  	0,334,333,1,0,0,0,335,336,1,0,0,0,336,334,1,0,0,0,336,337,1,0,0,0,337,
  	338,1,0,0,0,338,339,5,55,0,0,339,33,1,0,0,0,340,341,5,23,0,0,341,342,
  	5,56,0,0,342,343,3,70,35,0,343,344,5,60,0,0,344,345,3,70,35,0,345,348,
  	5,57,0,0,346,347,5,24,0,0,347,349,3,66,33,0,348,346,1,0,0,0,348,349,1,
  	0,0,0,349,356,1,0,0,0,350,351,5,25,0,0,351,352,5,50,0,0,352,356,3,70,
  	35,0,353,354,5,26,0,0,354,356,5,69,0,0,355,340,1,0,0,0,355,350,1,0,0,
  	0,355,353,1,0,0,0,356,35,1,0,0,0,357,358,5,56,0,0,358,363,3,38,19,0,359,
  	360,5,60,0,0,360,362,3,38,19,0,361,359,1,0,0,0,362,365,1,0,0,0,363,361,
  	1,0,0,0,363,364,1,0,0,0,364,366,1,0,0,0,365,363,1,0,0,0,366,367,5,57,
  	0,0,367,370,1,0,0,0,368,370,3,38,19,0,369,357,1,0,0,0,369,368,1,0,0,0,
  	370,37,1,0,0,0,371,372,7,1,0,0,372,39,1,0,0,0,373,374,5,27,0,0,374,377,
  	3,68,34,0,375,376,5,28,0,0,376,378,3,74,37,0,377,375,1,0,0,0,377,378,
  	1,0,0,0,378,387,1,0,0,0,379,381,5,60,0,0,380,379,1,0,0,0,380,381,1,0,
  	0,0,381,382,1,0,0,0,382,383,5,29,0,0,383,384,5,58,0,0,384,385,3,58,29,
  	0,385,386,5,59,0,0,386,388,1,0,0,0,387,380,1,0,0,0,387,388,1,0,0,0,388,
  	390,1,0,0,0,389,391,5,62,0,0,390,389,1,0,0,0,390,391,1,0,0,0,391,398,
  	1,0,0,0,392,393,5,30,0,0,393,395,3,70,35,0,394,396,5,62,0,0,395,394,1,
  	0,0,0,395,396,1,0,0,0,396,398,1,0,0,0,397,373,1,0,0,0,397,392,1,0,0,0,
  	398,41,1,0,0,0,399,401,5,30,0,0,400,402,3,66,33,0,401,400,1,0,0,0,401,
  	402,1,0,0,0,402,403,1,0,0,0,403,405,3,70,35,0,404,406,5,62,0,0,405,404,
  	1,0,0,0,405,406,1,0,0,0,406,425,1,0,0,0,407,409,5,30,0,0,408,410,3,66,
  	33,0,409,408,1,0,0,0,409,410,1,0,0,0,410,411,1,0,0,0,411,412,5,58,0,0,
  	412,413,3,58,29,0,413,419,5,59,0,0,414,416,5,60,0,0,415,414,1,0,0,0,415,
  	416,1,0,0,0,416,417,1,0,0,0,417,418,5,31,0,0,418,420,3,70,35,0,419,415,
  	1,0,0,0,419,420,1,0,0,0,420,422,1,0,0,0,421,423,5,62,0,0,422,421,1,0,
  	0,0,422,423,1,0,0,0,423,425,1,0,0,0,424,399,1,0,0,0,424,407,1,0,0,0,425,
  	43,1,0,0,0,426,428,5,32,0,0,427,429,3,66,33,0,428,427,1,0,0,0,428,429,
  	1,0,0,0,429,430,1,0,0,0,430,431,5,58,0,0,431,432,3,58,29,0,432,443,5,
  	59,0,0,433,440,3,46,23,0,434,436,5,60,0,0,435,434,1,0,0,0,435,436,1,0,
  	0,0,436,437,1,0,0,0,437,439,3,46,23,0,438,435,1,0,0,0,439,442,1,0,0,0,
  	440,438,1,0,0,0,440,441,1,0,0,0,441,444,1,0,0,0,442,440,1,0,0,0,443,433,
  	1,0,0,0,443,444,1,0,0,0,444,446,1,0,0,0,445,447,5,62,0,0,446,445,1,0,
  	0,0,446,447,1,0,0,0,447,45,1,0,0,0,448,449,5,24,0,0,449,459,3,66,33,0,
  	450,451,5,33,0,0,451,459,3,70,35,0,452,453,5,34,0,0,453,459,3,70,35,0,
  	454,455,5,35,0,0,455,459,3,70,35,0,456,457,5,26,0,0,457,459,5,69,0,0,
  	458,448,1,0,0,0,458,450,1,0,0,0,458,452,1,0,0,0,458,454,1,0,0,0,458,456,
  	1,0,0,0,459,47,1,0,0,0,460,462,5,36,0,0,461,463,3,66,33,0,462,461,1,0,
  	0,0,462,463,1,0,0,0,463,465,1,0,0,0,464,466,5,69,0,0,465,464,1,0,0,0,
  	465,466,1,0,0,0,466,477,1,0,0,0,467,474,3,50,25,0,468,470,5,60,0,0,469,
  	468,1,0,0,0,469,470,1,0,0,0,470,471,1,0,0,0,471,473,3,50,25,0,472,469,
  	1,0,0,0,473,476,1,0,0,0,474,472,1,0,0,0,474,475,1,0,0,0,475,478,1,0,0,
  	0,476,474,1,0,0,0,477,467,1,0,0,0,477,478,1,0,0,0,478,479,1,0,0,0,479,
  	481,5,54,0,0,480,482,3,28,14,0,481,480,1,0,0,0,482,483,1,0,0,0,483,481,
  	1,0,0,0,483,484,1,0,0,0,484,485,1,0,0,0,485,486,5,55,0,0,486,49,1,0,0,
  	0,487,488,5,25,0,0,488,489,5,50,0,0,489,503,3,70,35,0,490,491,5,23,0,
  	0,491,492,5,56,0,0,492,493,3,70,35,0,493,494,5,60,0,0,494,495,3,70,35,
  	0,495,498,5,57,0,0,496,497,5,24,0,0,497,499,3,66,33,0,498,496,1,0,0,0,
  	498,499,1,0,0,0,499,503,1,0,0,0,500,501,5,26,0,0,501,503,5,69,0,0,502,
  	487,1,0,0,0,502,490,1,0,0,0,502,500,1,0,0,0,503,51,1,0,0,0,504,506,5,
  	37,0,0,505,507,3,66,33,0,506,505,1,0,0,0,506,507,1,0,0,0,507,508,1,0,
  	0,0,508,509,5,58,0,0,509,510,3,58,29,0,510,511,5,59,0,0,511,515,5,54,
  	0,0,512,514,3,28,14,0,513,512,1,0,0,0,514,517,1,0,0,0,515,513,1,0,0,0,
  	515,516,1,0,0,0,516,518,1,0,0,0,517,515,1,0,0,0,518,520,5,55,0,0,519,
  	521,3,54,27,0,520,519,1,0,0,0,520,521,1,0,0,0,521,53,1,0,0,0,522,523,
  	5,38,0,0,523,527,5,54,0,0,524,526,3,28,14,0,525,524,1,0,0,0,526,529,1,
  	0,0,0,527,525,1,0,0,0,527,528,1,0,0,0,528,530,1,0,0,0,529,527,1,0,0,0,
  	530,534,5,55,0,0,531,532,5,38,0,0,532,534,3,52,26,0,533,522,1,0,0,0,533,
  	531,1,0,0,0,534,55,1,0,0,0,535,537,5,39,0,0,536,538,3,66,33,0,537,536,
  	1,0,0,0,537,538,1,0,0,0,538,539,1,0,0,0,539,540,5,69,0,0,540,542,5,54,
  	0,0,541,543,3,28,14,0,542,541,1,0,0,0,543,544,1,0,0,0,544,542,1,0,0,0,
  	544,545,1,0,0,0,545,546,1,0,0,0,546,547,5,55,0,0,547,57,1,0,0,0,548,549,
  	6,29,-1,0,549,550,5,58,0,0,550,551,3,58,29,0,551,552,5,59,0,0,552,555,
  	1,0,0,0,553,555,3,60,30,0,554,548,1,0,0,0,554,553,1,0,0,0,555,564,1,0,
  	0,0,556,557,10,4,0,0,557,558,5,45,0,0,558,563,3,58,29,5,559,560,10,3,
  	0,0,560,561,5,46,0,0,561,563,3,58,29,4,562,556,1,0,0,0,562,559,1,0,0,
  	0,563,566,1,0,0,0,564,562,1,0,0,0,564,565,1,0,0,0,565,59,1,0,0,0,566,
  	564,1,0,0,0,567,568,5,40,0,0,568,569,5,58,0,0,569,570,3,62,31,0,570,571,
  	5,60,0,0,571,572,3,62,31,0,572,573,5,59,0,0,573,574,5,50,0,0,574,575,
  	3,72,36,0,575,581,1,0,0,0,576,577,3,68,34,0,577,578,3,64,32,0,578,579,
  	3,62,31,0,579,581,1,0,0,0,580,567,1,0,0,0,580,576,1,0,0,0,581,61,1,0,
  	0,0,582,585,3,68,34,0,583,585,3,84,42,0,584,582,1,0,0,0,584,583,1,0,0,
  	0,585,63,1,0,0,0,586,587,7,2,0,0,587,65,1,0,0,0,588,589,5,70,0,0,589,
  	67,1,0,0,0,590,591,7,3,0,0,591,69,1,0,0,0,592,593,7,4,0,0,593,71,1,0,
  	0,0,594,595,7,5,0,0,595,73,1,0,0,0,596,608,5,54,0,0,597,602,3,76,38,0,
  	598,599,5,60,0,0,599,601,3,76,38,0,600,598,1,0,0,0,601,604,1,0,0,0,602,
  	600,1,0,0,0,602,603,1,0,0,0,603,606,1,0,0,0,604,602,1,0,0,0,605,607,5,
  	60,0,0,606,605,1,0,0,0,606,607,1,0,0,0,607,609,1,0,0,0,608,597,1,0,0,
  	0,608,609,1,0,0,0,609,610,1,0,0,0,610,611,5,55,0,0,611,75,1,0,0,0,612,
  	613,3,78,39,0,613,614,5,61,0,0,614,615,3,80,40,0,615,77,1,0,0,0,616,617,
  	7,6,0,0,617,79,1,0,0,0,618,632,5,69,0,0,619,632,5,66,0,0,620,632,5,64,
  	0,0,621,632,5,67,0,0,622,632,5,68,0,0,623,632,5,42,0,0,624,632,5,43,0,
  	0,625,632,5,44,0,0,626,632,5,65,0,0,627,632,5,63,0,0,628,632,5,70,0,0,
  	629,632,3,74,37,0,630,632,3,82,41,0,631,618,1,0,0,0,631,619,1,0,0,0,631,
  	620,1,0,0,0,631,621,1,0,0,0,631,622,1,0,0,0,631,623,1,0,0,0,631,624,1,
  	0,0,0,631,625,1,0,0,0,631,626,1,0,0,0,631,627,1,0,0,0,631,628,1,0,0,0,
  	631,629,1,0,0,0,631,630,1,0,0,0,632,81,1,0,0,0,633,645,5,56,0,0,634,639,
  	3,80,40,0,635,636,5,60,0,0,636,638,3,80,40,0,637,635,1,0,0,0,638,641,
  	1,0,0,0,639,637,1,0,0,0,639,640,1,0,0,0,640,643,1,0,0,0,641,639,1,0,0,
  	0,642,644,5,60,0,0,643,642,1,0,0,0,643,644,1,0,0,0,644,646,1,0,0,0,645,
  	634,1,0,0,0,645,646,1,0,0,0,646,647,1,0,0,0,647,648,5,57,0,0,648,83,1,
  	0,0,0,649,650,7,7,0,0,650,85,1,0,0,0,94,87,92,100,108,115,118,125,128,
  	133,138,141,147,156,161,164,170,178,183,186,192,201,206,210,216,221,224,
  	227,232,237,241,246,267,274,278,284,288,294,305,312,316,322,327,330,336,
  	348,355,363,369,377,380,387,390,395,397,401,405,409,415,419,422,424,428,
  	435,440,443,446,458,462,465,469,474,477,483,498,502,506,515,520,527,533,
  	537,544,554,562,564,580,584,602,606,608,631,639,643,645
  };
  staticData->serializedATN = antlr4::atn::SerializedATNView(serializedATNSegment, sizeof(serializedATNSegment) / sizeof(serializedATNSegment[0]));

  antlr4::atn::ATNDeserializer deserializer;
  staticData->atn = deserializer.deserialize(staticData->serializedATN);

  const size_t count = staticData->atn->getNumberOfDecisions();
  staticData->decisionToDFA.reserve(count);
  for (size_t i = 0; i < count; i++) { 
    staticData->decisionToDFA.emplace_back(staticData->atn->getDecisionState(i), i);
  }
  testflowdslParserStaticData = staticData.release();
}

}

TestFlowDSLParser::TestFlowDSLParser(TokenStream *input) : TestFlowDSLParser(input, antlr4::atn::ParserATNSimulatorOptions()) {}

TestFlowDSLParser::TestFlowDSLParser(TokenStream *input, const antlr4::atn::ParserATNSimulatorOptions &options) : Parser(input) {
  TestFlowDSLParser::initialize();
  _interpreter = new atn::ParserATNSimulator(this, *testflowdslParserStaticData->atn, testflowdslParserStaticData->decisionToDFA, testflowdslParserStaticData->sharedContextCache, options);
}

TestFlowDSLParser::~TestFlowDSLParser() {
  delete _interpreter;
}

const atn::ATN& TestFlowDSLParser::getATN() const {
  return *testflowdslParserStaticData->atn;
}

std::string TestFlowDSLParser::getGrammarFileName() const {
  return "TestFlowDSL.g4";
}

const std::vector<std::string>& TestFlowDSLParser::getRuleNames() const {
  return testflowdslParserStaticData->ruleNames;
}

const dfa::Vocabulary& TestFlowDSLParser::getVocabulary() const {
  return testflowdslParserStaticData->vocabulary;
}

antlr4::atn::SerializedATNView TestFlowDSLParser::getSerializedATN() const {
  return testflowdslParserStaticData->serializedATN;
}


//----------------- ScriptContext ------------------------------------------------------------------

TestFlowDSLParser::ScriptContext::ScriptContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::ScriptContext::EOF() {
  return getToken(TestFlowDSLParser::EOF, 0);
}

TestFlowDSLParser::CaseHeaderContext* TestFlowDSLParser::ScriptContext::caseHeader() {
  return getRuleContext<TestFlowDSLParser::CaseHeaderContext>(0);
}

std::vector<TestFlowDSLParser::TopElementContext *> TestFlowDSLParser::ScriptContext::topElement() {
  return getRuleContexts<TestFlowDSLParser::TopElementContext>();
}

TestFlowDSLParser::TopElementContext* TestFlowDSLParser::ScriptContext::topElement(size_t i) {
  return getRuleContext<TestFlowDSLParser::TopElementContext>(i);
}


size_t TestFlowDSLParser::ScriptContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleScript;
}


std::any TestFlowDSLParser::ScriptContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitScript(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ScriptContext* TestFlowDSLParser::script() {
  ScriptContext *_localctx = _tracker.createInstance<ScriptContext>(_ctx, getState());
  enterRule(_localctx, 0, TestFlowDSLParser::RuleScript);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(87);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::CASE_KW) {
      setState(86);
      caseHeader();
    }
    setState(92);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::ROLE_KW)
      | (1ULL << TestFlowDSLParser::PARAM_KW)
      | (1ULL << TestFlowDSLParser::SETUP_KW)
      | (1ULL << TestFlowDSLParser::PHASE_KW)
      | (1ULL << TestFlowDSLParser::CLEANUP_KW)
      | (1ULL << TestFlowDSLParser::SUBSCRIBE_KW))) != 0)) {
      setState(89);
      topElement();
      setState(94);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(95);
    match(TestFlowDSLParser::EOF);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- CaseHeaderContext ------------------------------------------------------------------

TestFlowDSLParser::CaseHeaderContext::CaseHeaderContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::CaseHeaderContext::CASE_KW() {
  return getToken(TestFlowDSLParser::CASE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::CaseHeaderContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

tree::TerminalNode* TestFlowDSLParser::CaseHeaderContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}


size_t TestFlowDSLParser::CaseHeaderContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleCaseHeader;
}


std::any TestFlowDSLParser::CaseHeaderContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitCaseHeader(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::CaseHeaderContext* TestFlowDSLParser::caseHeader() {
  CaseHeaderContext *_localctx = _tracker.createInstance<CaseHeaderContext>(_ctx, getState());
  enterRule(_localctx, 2, TestFlowDSLParser::RuleCaseHeader);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(97);
    match(TestFlowDSLParser::CASE_KW);
    setState(98);
    match(TestFlowDSLParser::STRING);
    setState(100);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(99);
      match(TestFlowDSLParser::SEMI);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- TopElementContext ------------------------------------------------------------------

TestFlowDSLParser::TopElementContext::TopElementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::RoleDeclContext* TestFlowDSLParser::TopElementContext::roleDecl() {
  return getRuleContext<TestFlowDSLParser::RoleDeclContext>(0);
}

TestFlowDSLParser::ParamDeclContext* TestFlowDSLParser::TopElementContext::paramDecl() {
  return getRuleContext<TestFlowDSLParser::ParamDeclContext>(0);
}

TestFlowDSLParser::SubscribeDeclContext* TestFlowDSLParser::TopElementContext::subscribeDecl() {
  return getRuleContext<TestFlowDSLParser::SubscribeDeclContext>(0);
}

TestFlowDSLParser::SetupBlockContext* TestFlowDSLParser::TopElementContext::setupBlock() {
  return getRuleContext<TestFlowDSLParser::SetupBlockContext>(0);
}

TestFlowDSLParser::PhaseBlockContext* TestFlowDSLParser::TopElementContext::phaseBlock() {
  return getRuleContext<TestFlowDSLParser::PhaseBlockContext>(0);
}

TestFlowDSLParser::CleanupBlockContext* TestFlowDSLParser::TopElementContext::cleanupBlock() {
  return getRuleContext<TestFlowDSLParser::CleanupBlockContext>(0);
}


size_t TestFlowDSLParser::TopElementContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleTopElement;
}


std::any TestFlowDSLParser::TopElementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitTopElement(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::TopElementContext* TestFlowDSLParser::topElement() {
  TopElementContext *_localctx = _tracker.createInstance<TopElementContext>(_ctx, getState());
  enterRule(_localctx, 4, TestFlowDSLParser::RuleTopElement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(108);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::ROLE_KW: {
        enterOuterAlt(_localctx, 1);
        setState(102);
        roleDecl();
        break;
      }

      case TestFlowDSLParser::PARAM_KW: {
        enterOuterAlt(_localctx, 2);
        setState(103);
        paramDecl();
        break;
      }

      case TestFlowDSLParser::SUBSCRIBE_KW: {
        enterOuterAlt(_localctx, 3);
        setState(104);
        subscribeDecl();
        break;
      }

      case TestFlowDSLParser::SETUP_KW: {
        enterOuterAlt(_localctx, 4);
        setState(105);
        setupBlock();
        break;
      }

      case TestFlowDSLParser::PHASE_KW: {
        enterOuterAlt(_localctx, 5);
        setState(106);
        phaseBlock();
        break;
      }

      case TestFlowDSLParser::CLEANUP_KW: {
        enterOuterAlt(_localctx, 6);
        setState(107);
        cleanupBlock();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- RoleDeclContext ------------------------------------------------------------------

TestFlowDSLParser::RoleDeclContext::RoleDeclContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::RoleDeclContext::ROLE_KW() {
  return getToken(TestFlowDSLParser::ROLE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::RoleDeclContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}

tree::TerminalNode* TestFlowDSLParser::RoleDeclContext::EQ() {
  return getToken(TestFlowDSLParser::EQ, 0);
}

tree::TerminalNode* TestFlowDSLParser::RoleDeclContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

TestFlowDSLParser::JsonArrayContext* TestFlowDSLParser::RoleDeclContext::jsonArray() {
  return getRuleContext<TestFlowDSLParser::JsonArrayContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::RoleDeclContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}


size_t TestFlowDSLParser::RoleDeclContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleRoleDecl;
}


std::any TestFlowDSLParser::RoleDeclContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitRoleDecl(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::RoleDeclContext* TestFlowDSLParser::roleDecl() {
  RoleDeclContext *_localctx = _tracker.createInstance<RoleDeclContext>(_ctx, getState());
  enterRule(_localctx, 6, TestFlowDSLParser::RuleRoleDecl);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(110);
    match(TestFlowDSLParser::ROLE_KW);
    setState(111);
    match(TestFlowDSLParser::IDENT);
    setState(112);
    match(TestFlowDSLParser::EQ);
    setState(115);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STRING: {
        setState(113);
        match(TestFlowDSLParser::STRING);
        break;
      }

      case TestFlowDSLParser::LBRACKET: {
        setState(114);
        jsonArray();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    setState(118);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(117);
      match(TestFlowDSLParser::SEMI);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ParamDeclContext ------------------------------------------------------------------

TestFlowDSLParser::ParamDeclContext::ParamDeclContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::ParamDeclContext::PARAM_KW() {
  return getToken(TestFlowDSLParser::PARAM_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParamDeclContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParamDeclContext::EQ() {
  return getToken(TestFlowDSLParser::EQ, 0);
}

TestFlowDSLParser::LiteralValueContext* TestFlowDSLParser::ParamDeclContext::literalValue() {
  return getRuleContext<TestFlowDSLParser::LiteralValueContext>(0);
}

TestFlowDSLParser::JsonArrayContext* TestFlowDSLParser::ParamDeclContext::jsonArray() {
  return getRuleContext<TestFlowDSLParser::JsonArrayContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::ParamDeclContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}


size_t TestFlowDSLParser::ParamDeclContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleParamDecl;
}


std::any TestFlowDSLParser::ParamDeclContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitParamDecl(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ParamDeclContext* TestFlowDSLParser::paramDecl() {
  ParamDeclContext *_localctx = _tracker.createInstance<ParamDeclContext>(_ctx, getState());
  enterRule(_localctx, 8, TestFlowDSLParser::RuleParamDecl);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(120);
    match(TestFlowDSLParser::PARAM_KW);
    setState(121);
    match(TestFlowDSLParser::IDENT);
    setState(122);
    match(TestFlowDSLParser::EQ);
    setState(125);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::TRUE_KW:
      case TestFlowDSLParser::FALSE_KW:
      case TestFlowDSLParser::NULL_KW:
      case TestFlowDSLParser::PARAM_DURATION_LIT:
      case TestFlowDSLParser::PARAM_REF:
      case TestFlowDSLParser::DURATION_LIT:
      case TestFlowDSLParser::FLOAT:
      case TestFlowDSLParser::INTEGER:
      case TestFlowDSLParser::STRING:
      case TestFlowDSLParser::IDENT: {
        setState(123);
        literalValue();
        break;
      }

      case TestFlowDSLParser::LBRACKET: {
        setState(124);
        jsonArray();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    setState(128);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(127);
      match(TestFlowDSLParser::SEMI);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- SetupBlockContext ------------------------------------------------------------------

TestFlowDSLParser::SetupBlockContext::SetupBlockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::SetupBlockContext::SETUP_KW() {
  return getToken(TestFlowDSLParser::SETUP_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::SetupBlockContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::SetupBlockContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

std::vector<TestFlowDSLParser::PhaseClauseContext *> TestFlowDSLParser::SetupBlockContext::phaseClause() {
  return getRuleContexts<TestFlowDSLParser::PhaseClauseContext>();
}

TestFlowDSLParser::PhaseClauseContext* TestFlowDSLParser::SetupBlockContext::phaseClause(size_t i) {
  return getRuleContext<TestFlowDSLParser::PhaseClauseContext>(i);
}

std::vector<TestFlowDSLParser::PhaseElementContext *> TestFlowDSLParser::SetupBlockContext::phaseElement() {
  return getRuleContexts<TestFlowDSLParser::PhaseElementContext>();
}

TestFlowDSLParser::PhaseElementContext* TestFlowDSLParser::SetupBlockContext::phaseElement(size_t i) {
  return getRuleContext<TestFlowDSLParser::PhaseElementContext>(i);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::SetupBlockContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::SetupBlockContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::SetupBlockContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleSetupBlock;
}


std::any TestFlowDSLParser::SetupBlockContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitSetupBlock(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::SetupBlockContext* TestFlowDSLParser::setupBlock() {
  SetupBlockContext *_localctx = _tracker.createInstance<SetupBlockContext>(_ctx, getState());
  enterRule(_localctx, 10, TestFlowDSLParser::RuleSetupBlock);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(130);
    match(TestFlowDSLParser::SETUP_KW);
    setState(141);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::BUDGET_KW

    || _la == TestFlowDSLParser::TARGET_KW) {
      setState(131);
      phaseClause();
      setState(138);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::BUDGET_KW)
        | (1ULL << TestFlowDSLParser::TARGET_KW)
        | (1ULL << TestFlowDSLParser::COMMA))) != 0)) {
        setState(133);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(132);
          match(TestFlowDSLParser::COMMA);
        }
        setState(135);
        phaseClause();
        setState(140);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(143);
    match(TestFlowDSLParser::LBRACE);
    setState(147);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (((((_la - 10) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 10)) & ((1ULL << (TestFlowDSLParser::SUBSCRIBE_KW - 10))
      | (1ULL << (TestFlowDSLParser::WHEN_KW - 10))
      | (1ULL << (TestFlowDSLParser::TASK_KW - 10))
      | (1ULL << (TestFlowDSLParser::WAIT_KW - 10))
      | (1ULL << (TestFlowDSLParser::ASSERT_KW - 10))
      | (1ULL << (TestFlowDSLParser::PARALLEL_KW - 10))
      | (1ULL << (TestFlowDSLParser::IF_KW - 10))
      | (1ULL << (TestFlowDSLParser::OPTIONAL_KW - 10))
      | (1ULL << (TestFlowDSLParser::IDENT - 10)))) != 0)) {
      setState(144);
      phaseElement();
      setState(149);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(150);
    match(TestFlowDSLParser::RBRACE);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- PhaseBlockContext ------------------------------------------------------------------

TestFlowDSLParser::PhaseBlockContext::PhaseBlockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::PhaseBlockContext::PHASE_KW() {
  return getToken(TestFlowDSLParser::PHASE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::PhaseBlockContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

tree::TerminalNode* TestFlowDSLParser::PhaseBlockContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::PhaseBlockContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

std::vector<TestFlowDSLParser::PhaseClauseContext *> TestFlowDSLParser::PhaseBlockContext::phaseClause() {
  return getRuleContexts<TestFlowDSLParser::PhaseClauseContext>();
}

TestFlowDSLParser::PhaseClauseContext* TestFlowDSLParser::PhaseBlockContext::phaseClause(size_t i) {
  return getRuleContext<TestFlowDSLParser::PhaseClauseContext>(i);
}

std::vector<TestFlowDSLParser::PhaseElementContext *> TestFlowDSLParser::PhaseBlockContext::phaseElement() {
  return getRuleContexts<TestFlowDSLParser::PhaseElementContext>();
}

TestFlowDSLParser::PhaseElementContext* TestFlowDSLParser::PhaseBlockContext::phaseElement(size_t i) {
  return getRuleContext<TestFlowDSLParser::PhaseElementContext>(i);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::PhaseBlockContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::PhaseBlockContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::PhaseBlockContext::getRuleIndex() const {
  return TestFlowDSLParser::RulePhaseBlock;
}


std::any TestFlowDSLParser::PhaseBlockContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitPhaseBlock(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::PhaseBlockContext* TestFlowDSLParser::phaseBlock() {
  PhaseBlockContext *_localctx = _tracker.createInstance<PhaseBlockContext>(_ctx, getState());
  enterRule(_localctx, 12, TestFlowDSLParser::RulePhaseBlock);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(152);
    match(TestFlowDSLParser::PHASE_KW);
    setState(153);
    match(TestFlowDSLParser::STRING);
    setState(164);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::BUDGET_KW

    || _la == TestFlowDSLParser::TARGET_KW) {
      setState(154);
      phaseClause();
      setState(161);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::BUDGET_KW)
        | (1ULL << TestFlowDSLParser::TARGET_KW)
        | (1ULL << TestFlowDSLParser::COMMA))) != 0)) {
        setState(156);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(155);
          match(TestFlowDSLParser::COMMA);
        }
        setState(158);
        phaseClause();
        setState(163);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(166);
    match(TestFlowDSLParser::LBRACE);
    setState(170);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (((((_la - 10) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 10)) & ((1ULL << (TestFlowDSLParser::SUBSCRIBE_KW - 10))
      | (1ULL << (TestFlowDSLParser::WHEN_KW - 10))
      | (1ULL << (TestFlowDSLParser::TASK_KW - 10))
      | (1ULL << (TestFlowDSLParser::WAIT_KW - 10))
      | (1ULL << (TestFlowDSLParser::ASSERT_KW - 10))
      | (1ULL << (TestFlowDSLParser::PARALLEL_KW - 10))
      | (1ULL << (TestFlowDSLParser::IF_KW - 10))
      | (1ULL << (TestFlowDSLParser::OPTIONAL_KW - 10))
      | (1ULL << (TestFlowDSLParser::IDENT - 10)))) != 0)) {
      setState(167);
      phaseElement();
      setState(172);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(173);
    match(TestFlowDSLParser::RBRACE);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- CleanupBlockContext ------------------------------------------------------------------

TestFlowDSLParser::CleanupBlockContext::CleanupBlockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::CleanupBlockContext::CLEANUP_KW() {
  return getToken(TestFlowDSLParser::CLEANUP_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::CleanupBlockContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::CleanupBlockContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

std::vector<TestFlowDSLParser::PhaseClauseContext *> TestFlowDSLParser::CleanupBlockContext::phaseClause() {
  return getRuleContexts<TestFlowDSLParser::PhaseClauseContext>();
}

TestFlowDSLParser::PhaseClauseContext* TestFlowDSLParser::CleanupBlockContext::phaseClause(size_t i) {
  return getRuleContext<TestFlowDSLParser::PhaseClauseContext>(i);
}

std::vector<TestFlowDSLParser::PhaseElementContext *> TestFlowDSLParser::CleanupBlockContext::phaseElement() {
  return getRuleContexts<TestFlowDSLParser::PhaseElementContext>();
}

TestFlowDSLParser::PhaseElementContext* TestFlowDSLParser::CleanupBlockContext::phaseElement(size_t i) {
  return getRuleContext<TestFlowDSLParser::PhaseElementContext>(i);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::CleanupBlockContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::CleanupBlockContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::CleanupBlockContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleCleanupBlock;
}


std::any TestFlowDSLParser::CleanupBlockContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitCleanupBlock(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::CleanupBlockContext* TestFlowDSLParser::cleanupBlock() {
  CleanupBlockContext *_localctx = _tracker.createInstance<CleanupBlockContext>(_ctx, getState());
  enterRule(_localctx, 14, TestFlowDSLParser::RuleCleanupBlock);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(175);
    match(TestFlowDSLParser::CLEANUP_KW);
    setState(186);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::BUDGET_KW

    || _la == TestFlowDSLParser::TARGET_KW) {
      setState(176);
      phaseClause();
      setState(183);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::BUDGET_KW)
        | (1ULL << TestFlowDSLParser::TARGET_KW)
        | (1ULL << TestFlowDSLParser::COMMA))) != 0)) {
        setState(178);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(177);
          match(TestFlowDSLParser::COMMA);
        }
        setState(180);
        phaseClause();
        setState(185);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(188);
    match(TestFlowDSLParser::LBRACE);
    setState(192);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (((((_la - 10) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 10)) & ((1ULL << (TestFlowDSLParser::SUBSCRIBE_KW - 10))
      | (1ULL << (TestFlowDSLParser::WHEN_KW - 10))
      | (1ULL << (TestFlowDSLParser::TASK_KW - 10))
      | (1ULL << (TestFlowDSLParser::WAIT_KW - 10))
      | (1ULL << (TestFlowDSLParser::ASSERT_KW - 10))
      | (1ULL << (TestFlowDSLParser::PARALLEL_KW - 10))
      | (1ULL << (TestFlowDSLParser::IF_KW - 10))
      | (1ULL << (TestFlowDSLParser::OPTIONAL_KW - 10))
      | (1ULL << (TestFlowDSLParser::IDENT - 10)))) != 0)) {
      setState(189);
      phaseElement();
      setState(194);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(195);
    match(TestFlowDSLParser::RBRACE);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- PhaseClauseContext ------------------------------------------------------------------

TestFlowDSLParser::PhaseClauseContext::PhaseClauseContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::PhaseClauseContext::BUDGET_KW() {
  return getToken(TestFlowDSLParser::BUDGET_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::PhaseClauseContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::PhaseClauseContext::TARGET_KW() {
  return getToken(TestFlowDSLParser::TARGET_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::PhaseClauseContext::ROLE_KW() {
  return getToken(TestFlowDSLParser::ROLE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::PhaseClauseContext::HOST_KW() {
  return getToken(TestFlowDSLParser::HOST_KW, 0);
}


size_t TestFlowDSLParser::PhaseClauseContext::getRuleIndex() const {
  return TestFlowDSLParser::RulePhaseClause;
}


std::any TestFlowDSLParser::PhaseClauseContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitPhaseClause(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::PhaseClauseContext* TestFlowDSLParser::phaseClause() {
  PhaseClauseContext *_localctx = _tracker.createInstance<PhaseClauseContext>(_ctx, getState());
  enterRule(_localctx, 16, TestFlowDSLParser::RulePhaseClause);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(201);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::BUDGET_KW: {
        enterOuterAlt(_localctx, 1);
        setState(197);
        match(TestFlowDSLParser::BUDGET_KW);
        setState(198);
        durationVal();
        break;
      }

      case TestFlowDSLParser::TARGET_KW: {
        enterOuterAlt(_localctx, 2);
        setState(199);
        match(TestFlowDSLParser::TARGET_KW);
        setState(200);
        _la = _input->LA(1);
        if (!(_la == TestFlowDSLParser::ROLE_KW

        || _la == TestFlowDSLParser::HOST_KW)) {
        _errHandler->recoverInline(this);
        }
        else {
          _errHandler->reportMatch(this);
          consume();
        }
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- PhaseElementContext ------------------------------------------------------------------

TestFlowDSLParser::PhaseElementContext::PhaseElementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::SubscribeDeclContext* TestFlowDSLParser::PhaseElementContext::subscribeDecl() {
  return getRuleContext<TestFlowDSLParser::SubscribeDeclContext>(0);
}

TestFlowDSLParser::WhenDeclContext* TestFlowDSLParser::PhaseElementContext::whenDecl() {
  return getRuleContext<TestFlowDSLParser::WhenDeclContext>(0);
}

TestFlowDSLParser::FlowStmtContext* TestFlowDSLParser::PhaseElementContext::flowStmt() {
  return getRuleContext<TestFlowDSLParser::FlowStmtContext>(0);
}


size_t TestFlowDSLParser::PhaseElementContext::getRuleIndex() const {
  return TestFlowDSLParser::RulePhaseElement;
}


std::any TestFlowDSLParser::PhaseElementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitPhaseElement(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::PhaseElementContext* TestFlowDSLParser::phaseElement() {
  PhaseElementContext *_localctx = _tracker.createInstance<PhaseElementContext>(_ctx, getState());
  enterRule(_localctx, 18, TestFlowDSLParser::RulePhaseElement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(206);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::SUBSCRIBE_KW: {
        enterOuterAlt(_localctx, 1);
        setState(203);
        subscribeDecl();
        break;
      }

      case TestFlowDSLParser::WHEN_KW: {
        enterOuterAlt(_localctx, 2);
        setState(204);
        whenDecl();
        break;
      }

      case TestFlowDSLParser::TASK_KW:
      case TestFlowDSLParser::WAIT_KW:
      case TestFlowDSLParser::ASSERT_KW:
      case TestFlowDSLParser::PARALLEL_KW:
      case TestFlowDSLParser::IF_KW:
      case TestFlowDSLParser::OPTIONAL_KW:
      case TestFlowDSLParser::IDENT: {
        enterOuterAlt(_localctx, 3);
        setState(205);
        flowStmt();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- SubscribeDeclContext ------------------------------------------------------------------

TestFlowDSLParser::SubscribeDeclContext::SubscribeDeclContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::SubscribeDeclContext::SUBSCRIBE_KW() {
  return getToken(TestFlowDSLParser::SUBSCRIBE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::SubscribeDeclContext::FROM_KW() {
  return getToken(TestFlowDSLParser::FROM_KW, 0);
}

TestFlowDSLParser::SubscribeTargetsContext* TestFlowDSLParser::SubscribeDeclContext::subscribeTargets() {
  return getRuleContext<TestFlowDSLParser::SubscribeTargetsContext>(0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::SubscribeDeclContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

std::vector<TestFlowDSLParser::SubClauseContext *> TestFlowDSLParser::SubscribeDeclContext::subClause() {
  return getRuleContexts<TestFlowDSLParser::SubClauseContext>();
}

TestFlowDSLParser::SubClauseContext* TestFlowDSLParser::SubscribeDeclContext::subClause(size_t i) {
  return getRuleContext<TestFlowDSLParser::SubClauseContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::SubscribeDeclContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::SubscribeDeclContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::SubscribeDeclContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::SubscribeDeclContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleSubscribeDecl;
}


std::any TestFlowDSLParser::SubscribeDeclContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitSubscribeDecl(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::SubscribeDeclContext* TestFlowDSLParser::subscribeDecl() {
  SubscribeDeclContext *_localctx = _tracker.createInstance<SubscribeDeclContext>(_ctx, getState());
  enterRule(_localctx, 20, TestFlowDSLParser::RuleSubscribeDecl);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(208);
    match(TestFlowDSLParser::SUBSCRIBE_KW);
    setState(210);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::IDENT) {
      setState(209);
      stepId();
    }
    setState(212);
    match(TestFlowDSLParser::FROM_KW);
    setState(213);
    subscribeTargets();
    setState(224);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::PERIOD_KW)
      | (1ULL << TestFlowDSLParser::START_KW)
      | (1ULL << TestFlowDSLParser::DURATION_KW)
      | (1ULL << TestFlowDSLParser::SETUP_BUDGET_KW)
      | (1ULL << TestFlowDSLParser::UNTIL_KW)
      | (1ULL << TestFlowDSLParser::WINDOW_KW))) != 0)) {
      setState(214);
      subClause();
      setState(221);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::PERIOD_KW)
        | (1ULL << TestFlowDSLParser::START_KW)
        | (1ULL << TestFlowDSLParser::DURATION_KW)
        | (1ULL << TestFlowDSLParser::SETUP_BUDGET_KW)
        | (1ULL << TestFlowDSLParser::UNTIL_KW)
        | (1ULL << TestFlowDSLParser::WINDOW_KW)
        | (1ULL << TestFlowDSLParser::COMMA))) != 0)) {
        setState(216);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(215);
          match(TestFlowDSLParser::COMMA);
        }
        setState(218);
        subClause();
        setState(223);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(227);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(226);
      match(TestFlowDSLParser::SEMI);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- SubscribeTargetsContext ------------------------------------------------------------------

TestFlowDSLParser::SubscribeTargetsContext::SubscribeTargetsContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::SubscribeTargetsContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

std::vector<TestFlowDSLParser::PathExprContext *> TestFlowDSLParser::SubscribeTargetsContext::pathExpr() {
  return getRuleContexts<TestFlowDSLParser::PathExprContext>();
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::SubscribeTargetsContext::pathExpr(size_t i) {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::SubscribeTargetsContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::SubscribeTargetsContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::SubscribeTargetsContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::SubscribeTargetsContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleSubscribeTargets;
}


std::any TestFlowDSLParser::SubscribeTargetsContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitSubscribeTargets(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::SubscribeTargetsContext* TestFlowDSLParser::subscribeTargets() {
  SubscribeTargetsContext *_localctx = _tracker.createInstance<SubscribeTargetsContext>(_ctx, getState());
  enterRule(_localctx, 22, TestFlowDSLParser::RuleSubscribeTargets);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    size_t alt;
    setState(246);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::LBRACE: {
        enterOuterAlt(_localctx, 1);
        setState(229);
        match(TestFlowDSLParser::LBRACE);
        setState(230);
        pathExpr();
        setState(237);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 28, _ctx);
        while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
          if (alt == 1) {
            setState(232);
            _errHandler->sync(this);

            _la = _input->LA(1);
            if (_la == TestFlowDSLParser::COMMA) {
              setState(231);
              match(TestFlowDSLParser::COMMA);
            }
            setState(234);
            pathExpr(); 
          }
          setState(239);
          _errHandler->sync(this);
          alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 28, _ctx);
        }
        setState(241);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(240);
          match(TestFlowDSLParser::COMMA);
        }
        setState(243);
        match(TestFlowDSLParser::RBRACE);
        break;
      }

      case TestFlowDSLParser::RESOURCE_PATH:
      case TestFlowDSLParser::PARAM_REF: {
        enterOuterAlt(_localctx, 2);
        setState(245);
        pathExpr();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- SubClauseContext ------------------------------------------------------------------

TestFlowDSLParser::SubClauseContext::SubClauseContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::PERIOD_KW() {
  return getToken(TestFlowDSLParser::PERIOD_KW, 0);
}

std::vector<TestFlowDSLParser::DurationValContext *> TestFlowDSLParser::SubClauseContext::durationVal() {
  return getRuleContexts<TestFlowDSLParser::DurationValContext>();
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::SubClauseContext::durationVal(size_t i) {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::START_KW() {
  return getToken(TestFlowDSLParser::START_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::BEFORE_KW() {
  return getToken(TestFlowDSLParser::BEFORE_KW, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::SubClauseContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::DURATION_KW() {
  return getToken(TestFlowDSLParser::DURATION_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::SETUP_BUDGET_KW() {
  return getToken(TestFlowDSLParser::SETUP_BUDGET_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::WINDOW_KW() {
  return getToken(TestFlowDSLParser::WINDOW_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::LBRACKET() {
  return getToken(TestFlowDSLParser::LBRACKET, 0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::COMMA() {
  return getToken(TestFlowDSLParser::COMMA, 0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::RBRACKET() {
  return getToken(TestFlowDSLParser::RBRACKET, 0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::AFTER_KW() {
  return getToken(TestFlowDSLParser::AFTER_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::UNTIL_KW() {
  return getToken(TestFlowDSLParser::UNTIL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::SubClauseContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::SubClauseContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}


size_t TestFlowDSLParser::SubClauseContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleSubClause;
}


std::any TestFlowDSLParser::SubClauseContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitSubClause(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::SubClauseContext* TestFlowDSLParser::subClause() {
  SubClauseContext *_localctx = _tracker.createInstance<SubClauseContext>(_ctx, getState());
  enterRule(_localctx, 24, TestFlowDSLParser::RuleSubClause);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(274);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::PERIOD_KW: {
        enterOuterAlt(_localctx, 1);
        setState(248);
        match(TestFlowDSLParser::PERIOD_KW);
        setState(249);
        durationVal();
        break;
      }

      case TestFlowDSLParser::START_KW: {
        enterOuterAlt(_localctx, 2);
        setState(250);
        match(TestFlowDSLParser::START_KW);
        setState(251);
        durationVal();
        setState(252);
        match(TestFlowDSLParser::BEFORE_KW);
        setState(253);
        stepId();
        break;
      }

      case TestFlowDSLParser::DURATION_KW: {
        enterOuterAlt(_localctx, 3);
        setState(255);
        match(TestFlowDSLParser::DURATION_KW);
        setState(256);
        durationVal();
        break;
      }

      case TestFlowDSLParser::SETUP_BUDGET_KW: {
        enterOuterAlt(_localctx, 4);
        setState(257);
        match(TestFlowDSLParser::SETUP_BUDGET_KW);
        setState(258);
        durationVal();
        break;
      }

      case TestFlowDSLParser::WINDOW_KW: {
        enterOuterAlt(_localctx, 5);
        setState(259);
        match(TestFlowDSLParser::WINDOW_KW);
        setState(260);
        match(TestFlowDSLParser::LBRACKET);
        setState(261);
        durationVal();
        setState(262);
        match(TestFlowDSLParser::COMMA);
        setState(263);
        durationVal();
        setState(264);
        match(TestFlowDSLParser::RBRACKET);
        setState(267);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::AFTER_KW) {
          setState(265);
          match(TestFlowDSLParser::AFTER_KW);
          setState(266);
          stepId();
        }
        break;
      }

      case TestFlowDSLParser::UNTIL_KW: {
        enterOuterAlt(_localctx, 6);
        setState(269);
        match(TestFlowDSLParser::UNTIL_KW);
        setState(270);
        match(TestFlowDSLParser::LPAREN);
        setState(271);
        conditionExpr(0);
        setState(272);
        match(TestFlowDSLParser::RPAREN);
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- WhenDeclContext ------------------------------------------------------------------

TestFlowDSLParser::WhenDeclContext::WhenDeclContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::WhenDeclContext::WHEN_KW() {
  return getToken(TestFlowDSLParser::WHEN_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::WhenDeclContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::WhenDeclContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::WhenDeclContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}

tree::TerminalNode* TestFlowDSLParser::WhenDeclContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::WhenDeclContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::WhenDeclContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::WhenDeclContext::DELAY_KW() {
  return getToken(TestFlowDSLParser::DELAY_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::WhenDeclContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

std::vector<TestFlowDSLParser::FlowStmtContext *> TestFlowDSLParser::WhenDeclContext::flowStmt() {
  return getRuleContexts<TestFlowDSLParser::FlowStmtContext>();
}

TestFlowDSLParser::FlowStmtContext* TestFlowDSLParser::WhenDeclContext::flowStmt(size_t i) {
  return getRuleContext<TestFlowDSLParser::FlowStmtContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::WhenDeclContext::COMMA() {
  return getToken(TestFlowDSLParser::COMMA, 0);
}


size_t TestFlowDSLParser::WhenDeclContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleWhenDecl;
}


std::any TestFlowDSLParser::WhenDeclContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitWhenDecl(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::WhenDeclContext* TestFlowDSLParser::whenDecl() {
  WhenDeclContext *_localctx = _tracker.createInstance<WhenDeclContext>(_ctx, getState());
  enterRule(_localctx, 26, TestFlowDSLParser::RuleWhenDecl);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(276);
    match(TestFlowDSLParser::WHEN_KW);
    setState(278);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::IDENT) {
      setState(277);
      stepId();
    }
    setState(280);
    match(TestFlowDSLParser::LPAREN);
    setState(281);
    conditionExpr(0);
    setState(282);
    match(TestFlowDSLParser::RPAREN);
    setState(288);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::DELAY_KW

    || _la == TestFlowDSLParser::COMMA) {
      setState(284);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COMMA) {
        setState(283);
        match(TestFlowDSLParser::COMMA);
      }
      setState(286);
      match(TestFlowDSLParser::DELAY_KW);
      setState(287);
      durationVal();
    }
    setState(290);
    match(TestFlowDSLParser::LBRACE);
    setState(292); 
    _errHandler->sync(this);
    _la = _input->LA(1);
    do {
      setState(291);
      flowStmt();
      setState(294); 
      _errHandler->sync(this);
      _la = _input->LA(1);
    } while (((((_la - 21) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 21)) & ((1ULL << (TestFlowDSLParser::TASK_KW - 21))
      | (1ULL << (TestFlowDSLParser::WAIT_KW - 21))
      | (1ULL << (TestFlowDSLParser::ASSERT_KW - 21))
      | (1ULL << (TestFlowDSLParser::PARALLEL_KW - 21))
      | (1ULL << (TestFlowDSLParser::IF_KW - 21))
      | (1ULL << (TestFlowDSLParser::OPTIONAL_KW - 21))
      | (1ULL << (TestFlowDSLParser::IDENT - 21)))) != 0));
    setState(296);
    match(TestFlowDSLParser::RBRACE);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- FlowStmtContext ------------------------------------------------------------------

TestFlowDSLParser::FlowStmtContext::FlowStmtContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::RetrieveAssignStmtContext* TestFlowDSLParser::FlowStmtContext::retrieveAssignStmt() {
  return getRuleContext<TestFlowDSLParser::RetrieveAssignStmtContext>(0);
}

TestFlowDSLParser::TaskBlockContext* TestFlowDSLParser::FlowStmtContext::taskBlock() {
  return getRuleContext<TestFlowDSLParser::TaskBlockContext>(0);
}

TestFlowDSLParser::AssertStmtContext* TestFlowDSLParser::FlowStmtContext::assertStmt() {
  return getRuleContext<TestFlowDSLParser::AssertStmtContext>(0);
}

TestFlowDSLParser::WaitStmtContext* TestFlowDSLParser::FlowStmtContext::waitStmt() {
  return getRuleContext<TestFlowDSLParser::WaitStmtContext>(0);
}

TestFlowDSLParser::ParallelBlockContext* TestFlowDSLParser::FlowStmtContext::parallelBlock() {
  return getRuleContext<TestFlowDSLParser::ParallelBlockContext>(0);
}

TestFlowDSLParser::IfBlockContext* TestFlowDSLParser::FlowStmtContext::ifBlock() {
  return getRuleContext<TestFlowDSLParser::IfBlockContext>(0);
}

TestFlowDSLParser::OptionalBlockContext* TestFlowDSLParser::FlowStmtContext::optionalBlock() {
  return getRuleContext<TestFlowDSLParser::OptionalBlockContext>(0);
}


size_t TestFlowDSLParser::FlowStmtContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleFlowStmt;
}


std::any TestFlowDSLParser::FlowStmtContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitFlowStmt(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::FlowStmtContext* TestFlowDSLParser::flowStmt() {
  FlowStmtContext *_localctx = _tracker.createInstance<FlowStmtContext>(_ctx, getState());
  enterRule(_localctx, 28, TestFlowDSLParser::RuleFlowStmt);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(305);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::IDENT: {
        enterOuterAlt(_localctx, 1);
        setState(298);
        retrieveAssignStmt();
        break;
      }

      case TestFlowDSLParser::TASK_KW: {
        enterOuterAlt(_localctx, 2);
        setState(299);
        taskBlock();
        break;
      }

      case TestFlowDSLParser::ASSERT_KW: {
        enterOuterAlt(_localctx, 3);
        setState(300);
        assertStmt();
        break;
      }

      case TestFlowDSLParser::WAIT_KW: {
        enterOuterAlt(_localctx, 4);
        setState(301);
        waitStmt();
        break;
      }

      case TestFlowDSLParser::PARALLEL_KW: {
        enterOuterAlt(_localctx, 5);
        setState(302);
        parallelBlock();
        break;
      }

      case TestFlowDSLParser::IF_KW: {
        enterOuterAlt(_localctx, 6);
        setState(303);
        ifBlock();
        break;
      }

      case TestFlowDSLParser::OPTIONAL_KW: {
        enterOuterAlt(_localctx, 7);
        setState(304);
        optionalBlock();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- RetrieveAssignStmtContext ------------------------------------------------------------------

TestFlowDSLParser::RetrieveAssignStmtContext::RetrieveAssignStmtContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::RetrieveAssignStmtContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}

tree::TerminalNode* TestFlowDSLParser::RetrieveAssignStmtContext::EQ() {
  return getToken(TestFlowDSLParser::EQ, 0);
}

tree::TerminalNode* TestFlowDSLParser::RetrieveAssignStmtContext::RETRIEVE_KW() {
  return getToken(TestFlowDSLParser::RETRIEVE_KW, 0);
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::RetrieveAssignStmtContext::pathExpr() {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::RetrieveAssignStmtContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}


size_t TestFlowDSLParser::RetrieveAssignStmtContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleRetrieveAssignStmt;
}


std::any TestFlowDSLParser::RetrieveAssignStmtContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitRetrieveAssignStmt(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::RetrieveAssignStmtContext* TestFlowDSLParser::retrieveAssignStmt() {
  RetrieveAssignStmtContext *_localctx = _tracker.createInstance<RetrieveAssignStmtContext>(_ctx, getState());
  enterRule(_localctx, 30, TestFlowDSLParser::RuleRetrieveAssignStmt);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(307);
    match(TestFlowDSLParser::IDENT);
    setState(308);
    match(TestFlowDSLParser::EQ);
    setState(309);
    match(TestFlowDSLParser::RETRIEVE_KW);
    setState(310);
    pathExpr();
    setState(312);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(311);
      match(TestFlowDSLParser::SEMI);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- TaskBlockContext ------------------------------------------------------------------

TestFlowDSLParser::TaskBlockContext::TaskBlockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::TaskBlockContext::TASK_KW() {
  return getToken(TestFlowDSLParser::TASK_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::TaskBlockContext::ON_KW() {
  return getToken(TestFlowDSLParser::ON_KW, 0);
}

TestFlowDSLParser::NodeTargetContext* TestFlowDSLParser::TaskBlockContext::nodeTarget() {
  return getRuleContext<TestFlowDSLParser::NodeTargetContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::TaskBlockContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::TaskBlockContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::TaskBlockContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

std::vector<TestFlowDSLParser::TaskClauseContext *> TestFlowDSLParser::TaskBlockContext::taskClause() {
  return getRuleContexts<TestFlowDSLParser::TaskClauseContext>();
}

TestFlowDSLParser::TaskClauseContext* TestFlowDSLParser::TaskBlockContext::taskClause(size_t i) {
  return getRuleContext<TestFlowDSLParser::TaskClauseContext>(i);
}

std::vector<TestFlowDSLParser::LocalOpContext *> TestFlowDSLParser::TaskBlockContext::localOp() {
  return getRuleContexts<TestFlowDSLParser::LocalOpContext>();
}

TestFlowDSLParser::LocalOpContext* TestFlowDSLParser::TaskBlockContext::localOp(size_t i) {
  return getRuleContext<TestFlowDSLParser::LocalOpContext>(i);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::TaskBlockContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::TaskBlockContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::TaskBlockContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleTaskBlock;
}


std::any TestFlowDSLParser::TaskBlockContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitTaskBlock(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::TaskBlockContext* TestFlowDSLParser::taskBlock() {
  TaskBlockContext *_localctx = _tracker.createInstance<TaskBlockContext>(_ctx, getState());
  enterRule(_localctx, 32, TestFlowDSLParser::RuleTaskBlock);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(314);
    match(TestFlowDSLParser::TASK_KW);
    setState(316);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::IDENT) {
      setState(315);
      stepId();
    }
    setState(318);
    match(TestFlowDSLParser::ON_KW);
    setState(319);
    nodeTarget();
    setState(330);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::WINDOW_KW)
      | (1ULL << TestFlowDSLParser::SYNC_KW)
      | (1ULL << TestFlowDSLParser::ITEM_KW))) != 0)) {
      setState(320);
      taskClause();
      setState(327);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::WINDOW_KW)
        | (1ULL << TestFlowDSLParser::SYNC_KW)
        | (1ULL << TestFlowDSLParser::ITEM_KW)
        | (1ULL << TestFlowDSLParser::COMMA))) != 0)) {
        setState(322);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(321);
          match(TestFlowDSLParser::COMMA);
        }
        setState(324);
        taskClause();
        setState(329);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(332);
    match(TestFlowDSLParser::LBRACE);
    setState(334); 
    _errHandler->sync(this);
    _la = _input->LA(1);
    do {
      setState(333);
      localOp();
      setState(336); 
      _errHandler->sync(this);
      _la = _input->LA(1);
    } while (_la == TestFlowDSLParser::EXEC_KW

    || _la == TestFlowDSLParser::WAIT_KW);
    setState(338);
    match(TestFlowDSLParser::RBRACE);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- TaskClauseContext ------------------------------------------------------------------

TestFlowDSLParser::TaskClauseContext::TaskClauseContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::TaskClauseContext::WINDOW_KW() {
  return getToken(TestFlowDSLParser::WINDOW_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::TaskClauseContext::LBRACKET() {
  return getToken(TestFlowDSLParser::LBRACKET, 0);
}

std::vector<TestFlowDSLParser::DurationValContext *> TestFlowDSLParser::TaskClauseContext::durationVal() {
  return getRuleContexts<TestFlowDSLParser::DurationValContext>();
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::TaskClauseContext::durationVal(size_t i) {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::TaskClauseContext::COMMA() {
  return getToken(TestFlowDSLParser::COMMA, 0);
}

tree::TerminalNode* TestFlowDSLParser::TaskClauseContext::RBRACKET() {
  return getToken(TestFlowDSLParser::RBRACKET, 0);
}

tree::TerminalNode* TestFlowDSLParser::TaskClauseContext::AFTER_KW() {
  return getToken(TestFlowDSLParser::AFTER_KW, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::TaskClauseContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::TaskClauseContext::SYNC_KW() {
  return getToken(TestFlowDSLParser::SYNC_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::TaskClauseContext::LTE() {
  return getToken(TestFlowDSLParser::LTE, 0);
}

tree::TerminalNode* TestFlowDSLParser::TaskClauseContext::ITEM_KW() {
  return getToken(TestFlowDSLParser::ITEM_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::TaskClauseContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}


size_t TestFlowDSLParser::TaskClauseContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleTaskClause;
}


std::any TestFlowDSLParser::TaskClauseContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitTaskClause(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::TaskClauseContext* TestFlowDSLParser::taskClause() {
  TaskClauseContext *_localctx = _tracker.createInstance<TaskClauseContext>(_ctx, getState());
  enterRule(_localctx, 34, TestFlowDSLParser::RuleTaskClause);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(355);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::WINDOW_KW: {
        enterOuterAlt(_localctx, 1);
        setState(340);
        match(TestFlowDSLParser::WINDOW_KW);
        setState(341);
        match(TestFlowDSLParser::LBRACKET);
        setState(342);
        durationVal();
        setState(343);
        match(TestFlowDSLParser::COMMA);
        setState(344);
        durationVal();
        setState(345);
        match(TestFlowDSLParser::RBRACKET);
        setState(348);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::AFTER_KW) {
          setState(346);
          match(TestFlowDSLParser::AFTER_KW);
          setState(347);
          stepId();
        }
        break;
      }

      case TestFlowDSLParser::SYNC_KW: {
        enterOuterAlt(_localctx, 2);
        setState(350);
        match(TestFlowDSLParser::SYNC_KW);
        setState(351);
        match(TestFlowDSLParser::LTE);
        setState(352);
        durationVal();
        break;
      }

      case TestFlowDSLParser::ITEM_KW: {
        enterOuterAlt(_localctx, 3);
        setState(353);
        match(TestFlowDSLParser::ITEM_KW);
        setState(354);
        match(TestFlowDSLParser::STRING);
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- NodeTargetContext ------------------------------------------------------------------

TestFlowDSLParser::NodeTargetContext::NodeTargetContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::NodeTargetContext::LBRACKET() {
  return getToken(TestFlowDSLParser::LBRACKET, 0);
}

std::vector<TestFlowDSLParser::NodeRefContext *> TestFlowDSLParser::NodeTargetContext::nodeRef() {
  return getRuleContexts<TestFlowDSLParser::NodeRefContext>();
}

TestFlowDSLParser::NodeRefContext* TestFlowDSLParser::NodeTargetContext::nodeRef(size_t i) {
  return getRuleContext<TestFlowDSLParser::NodeRefContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::NodeTargetContext::RBRACKET() {
  return getToken(TestFlowDSLParser::RBRACKET, 0);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::NodeTargetContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::NodeTargetContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::NodeTargetContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleNodeTarget;
}


std::any TestFlowDSLParser::NodeTargetContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitNodeTarget(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::NodeTargetContext* TestFlowDSLParser::nodeTarget() {
  NodeTargetContext *_localctx = _tracker.createInstance<NodeTargetContext>(_ctx, getState());
  enterRule(_localctx, 36, TestFlowDSLParser::RuleNodeTarget);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(369);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::LBRACKET: {
        enterOuterAlt(_localctx, 1);
        setState(357);
        match(TestFlowDSLParser::LBRACKET);
        setState(358);
        nodeRef();
        setState(363);
        _errHandler->sync(this);
        _la = _input->LA(1);
        while (_la == TestFlowDSLParser::COMMA) {
          setState(359);
          match(TestFlowDSLParser::COMMA);
          setState(360);
          nodeRef();
          setState(365);
          _errHandler->sync(this);
          _la = _input->LA(1);
        }
        setState(366);
        match(TestFlowDSLParser::RBRACKET);
        break;
      }

      case TestFlowDSLParser::PARAM_REF:
      case TestFlowDSLParser::STRING:
      case TestFlowDSLParser::IDENT: {
        enterOuterAlt(_localctx, 2);
        setState(368);
        nodeRef();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- NodeRefContext ------------------------------------------------------------------

TestFlowDSLParser::NodeRefContext::NodeRefContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::NodeRefContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}

tree::TerminalNode* TestFlowDSLParser::NodeRefContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

tree::TerminalNode* TestFlowDSLParser::NodeRefContext::PARAM_REF() {
  return getToken(TestFlowDSLParser::PARAM_REF, 0);
}


size_t TestFlowDSLParser::NodeRefContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleNodeRef;
}


std::any TestFlowDSLParser::NodeRefContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitNodeRef(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::NodeRefContext* TestFlowDSLParser::nodeRef() {
  NodeRefContext *_localctx = _tracker.createInstance<NodeRefContext>(_ctx, getState());
  enterRule(_localctx, 38, TestFlowDSLParser::RuleNodeRef);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(371);
    _la = _input->LA(1);
    if (!(((((_la - 65) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 65)) & ((1ULL << (TestFlowDSLParser::PARAM_REF - 65))
      | (1ULL << (TestFlowDSLParser::STRING - 65))
      | (1ULL << (TestFlowDSLParser::IDENT - 65)))) != 0))) {
    _errHandler->recoverInline(this);
    }
    else {
      _errHandler->reportMatch(this);
      consume();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- LocalOpContext ------------------------------------------------------------------

TestFlowDSLParser::LocalOpContext::LocalOpContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}


size_t TestFlowDSLParser::LocalOpContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleLocalOp;
}

void TestFlowDSLParser::LocalOpContext::copyFrom(LocalOpContext *ctx) {
  ParserRuleContext::copyFrom(ctx);
}

//----------------- LocalExecOpContext ------------------------------------------------------------------

tree::TerminalNode* TestFlowDSLParser::LocalExecOpContext::EXEC_KW() {
  return getToken(TestFlowDSLParser::EXEC_KW, 0);
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::LocalExecOpContext::pathExpr() {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::LocalExecOpContext::WITH_KW() {
  return getToken(TestFlowDSLParser::WITH_KW, 0);
}

TestFlowDSLParser::JsonObjectContext* TestFlowDSLParser::LocalExecOpContext::jsonObject() {
  return getRuleContext<TestFlowDSLParser::JsonObjectContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::LocalExecOpContext::GUARD_KW() {
  return getToken(TestFlowDSLParser::GUARD_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::LocalExecOpContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::LocalExecOpContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::LocalExecOpContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}

tree::TerminalNode* TestFlowDSLParser::LocalExecOpContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}

tree::TerminalNode* TestFlowDSLParser::LocalExecOpContext::COMMA() {
  return getToken(TestFlowDSLParser::COMMA, 0);
}

TestFlowDSLParser::LocalExecOpContext::LocalExecOpContext(LocalOpContext *ctx) { copyFrom(ctx); }


std::any TestFlowDSLParser::LocalExecOpContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitLocalExecOp(this);
  else
    return visitor->visitChildren(this);
}
//----------------- LocalWaitOpContext ------------------------------------------------------------------

tree::TerminalNode* TestFlowDSLParser::LocalWaitOpContext::WAIT_KW() {
  return getToken(TestFlowDSLParser::WAIT_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::LocalWaitOpContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::LocalWaitOpContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}

TestFlowDSLParser::LocalWaitOpContext::LocalWaitOpContext(LocalOpContext *ctx) { copyFrom(ctx); }


std::any TestFlowDSLParser::LocalWaitOpContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitLocalWaitOp(this);
  else
    return visitor->visitChildren(this);
}
TestFlowDSLParser::LocalOpContext* TestFlowDSLParser::localOp() {
  LocalOpContext *_localctx = _tracker.createInstance<LocalOpContext>(_ctx, getState());
  enterRule(_localctx, 40, TestFlowDSLParser::RuleLocalOp);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(397);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::EXEC_KW: {
        _localctx = _tracker.createInstance<TestFlowDSLParser::LocalExecOpContext>(_localctx);
        enterOuterAlt(_localctx, 1);
        setState(373);
        match(TestFlowDSLParser::EXEC_KW);
        setState(374);
        pathExpr();
        setState(377);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::WITH_KW) {
          setState(375);
          match(TestFlowDSLParser::WITH_KW);
          setState(376);
          jsonObject();
        }
        setState(387);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::GUARD_KW

        || _la == TestFlowDSLParser::COMMA) {
          setState(380);
          _errHandler->sync(this);

          _la = _input->LA(1);
          if (_la == TestFlowDSLParser::COMMA) {
            setState(379);
            match(TestFlowDSLParser::COMMA);
          }
          setState(382);
          match(TestFlowDSLParser::GUARD_KW);
          setState(383);
          match(TestFlowDSLParser::LPAREN);
          setState(384);
          conditionExpr(0);
          setState(385);
          match(TestFlowDSLParser::RPAREN);
        }
        setState(390);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::SEMI) {
          setState(389);
          match(TestFlowDSLParser::SEMI);
        }
        break;
      }

      case TestFlowDSLParser::WAIT_KW: {
        _localctx = _tracker.createInstance<TestFlowDSLParser::LocalWaitOpContext>(_localctx);
        enterOuterAlt(_localctx, 2);
        setState(392);
        match(TestFlowDSLParser::WAIT_KW);
        setState(393);
        durationVal();
        setState(395);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::SEMI) {
          setState(394);
          match(TestFlowDSLParser::SEMI);
        }
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- WaitStmtContext ------------------------------------------------------------------

TestFlowDSLParser::WaitStmtContext::WaitStmtContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}


size_t TestFlowDSLParser::WaitStmtContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleWaitStmt;
}

void TestFlowDSLParser::WaitStmtContext::copyFrom(WaitStmtContext *ctx) {
  ParserRuleContext::copyFrom(ctx);
}

//----------------- WaitCondStmtContext ------------------------------------------------------------------

tree::TerminalNode* TestFlowDSLParser::WaitCondStmtContext::WAIT_KW() {
  return getToken(TestFlowDSLParser::WAIT_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::WaitCondStmtContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::WaitCondStmtContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::WaitCondStmtContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::WaitCondStmtContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::WaitCondStmtContext::TIMEOUT_KW() {
  return getToken(TestFlowDSLParser::TIMEOUT_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::WaitCondStmtContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::WaitCondStmtContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}

tree::TerminalNode* TestFlowDSLParser::WaitCondStmtContext::COMMA() {
  return getToken(TestFlowDSLParser::COMMA, 0);
}

TestFlowDSLParser::WaitCondStmtContext::WaitCondStmtContext(WaitStmtContext *ctx) { copyFrom(ctx); }


std::any TestFlowDSLParser::WaitCondStmtContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitWaitCondStmt(this);
  else
    return visitor->visitChildren(this);
}
//----------------- WaitFixedStmtContext ------------------------------------------------------------------

tree::TerminalNode* TestFlowDSLParser::WaitFixedStmtContext::WAIT_KW() {
  return getToken(TestFlowDSLParser::WAIT_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::WaitFixedStmtContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::WaitFixedStmtContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::WaitFixedStmtContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}

TestFlowDSLParser::WaitFixedStmtContext::WaitFixedStmtContext(WaitStmtContext *ctx) { copyFrom(ctx); }


std::any TestFlowDSLParser::WaitFixedStmtContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitWaitFixedStmt(this);
  else
    return visitor->visitChildren(this);
}
TestFlowDSLParser::WaitStmtContext* TestFlowDSLParser::waitStmt() {
  WaitStmtContext *_localctx = _tracker.createInstance<WaitStmtContext>(_ctx, getState());
  enterRule(_localctx, 42, TestFlowDSLParser::RuleWaitStmt);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(424);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 60, _ctx)) {
    case 1: {
      _localctx = _tracker.createInstance<TestFlowDSLParser::WaitFixedStmtContext>(_localctx);
      enterOuterAlt(_localctx, 1);
      setState(399);
      match(TestFlowDSLParser::WAIT_KW);
      setState(401);
      _errHandler->sync(this);

      switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 54, _ctx)) {
      case 1: {
        setState(400);
        stepId();
        break;
      }

      default:
        break;
      }
      setState(403);
      durationVal();
      setState(405);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::SEMI) {
        setState(404);
        match(TestFlowDSLParser::SEMI);
      }
      break;
    }

    case 2: {
      _localctx = _tracker.createInstance<TestFlowDSLParser::WaitCondStmtContext>(_localctx);
      enterOuterAlt(_localctx, 2);
      setState(407);
      match(TestFlowDSLParser::WAIT_KW);
      setState(409);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::IDENT) {
        setState(408);
        stepId();
      }
      setState(411);
      match(TestFlowDSLParser::LPAREN);
      setState(412);
      conditionExpr(0);
      setState(413);
      match(TestFlowDSLParser::RPAREN);
      setState(419);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::TIMEOUT_KW

      || _la == TestFlowDSLParser::COMMA) {
        setState(415);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(414);
          match(TestFlowDSLParser::COMMA);
        }
        setState(417);
        match(TestFlowDSLParser::TIMEOUT_KW);
        setState(418);
        durationVal();
      }
      setState(422);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::SEMI) {
        setState(421);
        match(TestFlowDSLParser::SEMI);
      }
      break;
    }

    default:
      break;
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AssertStmtContext ------------------------------------------------------------------

TestFlowDSLParser::AssertStmtContext::AssertStmtContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::AssertStmtContext::ASSERT_KW() {
  return getToken(TestFlowDSLParser::ASSERT_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::AssertStmtContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::AssertStmtContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::AssertStmtContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::AssertStmtContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

std::vector<TestFlowDSLParser::AssertClauseContext *> TestFlowDSLParser::AssertStmtContext::assertClause() {
  return getRuleContexts<TestFlowDSLParser::AssertClauseContext>();
}

TestFlowDSLParser::AssertClauseContext* TestFlowDSLParser::AssertStmtContext::assertClause(size_t i) {
  return getRuleContext<TestFlowDSLParser::AssertClauseContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::AssertStmtContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::AssertStmtContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::AssertStmtContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::AssertStmtContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleAssertStmt;
}


std::any TestFlowDSLParser::AssertStmtContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitAssertStmt(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::AssertStmtContext* TestFlowDSLParser::assertStmt() {
  AssertStmtContext *_localctx = _tracker.createInstance<AssertStmtContext>(_ctx, getState());
  enterRule(_localctx, 44, TestFlowDSLParser::RuleAssertStmt);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(426);
    match(TestFlowDSLParser::ASSERT_KW);
    setState(428);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::IDENT) {
      setState(427);
      stepId();
    }
    setState(430);
    match(TestFlowDSLParser::LPAREN);
    setState(431);
    conditionExpr(0);
    setState(432);
    match(TestFlowDSLParser::RPAREN);
    setState(443);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::AFTER_KW)
      | (1ULL << TestFlowDSLParser::ITEM_KW)
      | (1ULL << TestFlowDSLParser::WITHIN_KW)
      | (1ULL << TestFlowDSLParser::HOLD_KW)
      | (1ULL << TestFlowDSLParser::OBSERVE_KW))) != 0)) {
      setState(433);
      assertClause();
      setState(440);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::AFTER_KW)
        | (1ULL << TestFlowDSLParser::ITEM_KW)
        | (1ULL << TestFlowDSLParser::WITHIN_KW)
        | (1ULL << TestFlowDSLParser::HOLD_KW)
        | (1ULL << TestFlowDSLParser::OBSERVE_KW)
        | (1ULL << TestFlowDSLParser::COMMA))) != 0)) {
        setState(435);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(434);
          match(TestFlowDSLParser::COMMA);
        }
        setState(437);
        assertClause();
        setState(442);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(446);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(445);
      match(TestFlowDSLParser::SEMI);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AssertClauseContext ------------------------------------------------------------------

TestFlowDSLParser::AssertClauseContext::AssertClauseContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::AssertClauseContext::AFTER_KW() {
  return getToken(TestFlowDSLParser::AFTER_KW, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::AssertClauseContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::AssertClauseContext::WITHIN_KW() {
  return getToken(TestFlowDSLParser::WITHIN_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::AssertClauseContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::AssertClauseContext::HOLD_KW() {
  return getToken(TestFlowDSLParser::HOLD_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::AssertClauseContext::OBSERVE_KW() {
  return getToken(TestFlowDSLParser::OBSERVE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::AssertClauseContext::ITEM_KW() {
  return getToken(TestFlowDSLParser::ITEM_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::AssertClauseContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}


size_t TestFlowDSLParser::AssertClauseContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleAssertClause;
}


std::any TestFlowDSLParser::AssertClauseContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitAssertClause(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::AssertClauseContext* TestFlowDSLParser::assertClause() {
  AssertClauseContext *_localctx = _tracker.createInstance<AssertClauseContext>(_ctx, getState());
  enterRule(_localctx, 46, TestFlowDSLParser::RuleAssertClause);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(458);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::AFTER_KW: {
        enterOuterAlt(_localctx, 1);
        setState(448);
        match(TestFlowDSLParser::AFTER_KW);
        setState(449);
        stepId();
        break;
      }

      case TestFlowDSLParser::WITHIN_KW: {
        enterOuterAlt(_localctx, 2);
        setState(450);
        match(TestFlowDSLParser::WITHIN_KW);
        setState(451);
        durationVal();
        break;
      }

      case TestFlowDSLParser::HOLD_KW: {
        enterOuterAlt(_localctx, 3);
        setState(452);
        match(TestFlowDSLParser::HOLD_KW);
        setState(453);
        durationVal();
        break;
      }

      case TestFlowDSLParser::OBSERVE_KW: {
        enterOuterAlt(_localctx, 4);
        setState(454);
        match(TestFlowDSLParser::OBSERVE_KW);
        setState(455);
        durationVal();
        break;
      }

      case TestFlowDSLParser::ITEM_KW: {
        enterOuterAlt(_localctx, 5);
        setState(456);
        match(TestFlowDSLParser::ITEM_KW);
        setState(457);
        match(TestFlowDSLParser::STRING);
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ParallelBlockContext ------------------------------------------------------------------

TestFlowDSLParser::ParallelBlockContext::ParallelBlockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::PARALLEL_KW() {
  return getToken(TestFlowDSLParser::PARALLEL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::ParallelBlockContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

std::vector<TestFlowDSLParser::ParallelClauseContext *> TestFlowDSLParser::ParallelBlockContext::parallelClause() {
  return getRuleContexts<TestFlowDSLParser::ParallelClauseContext>();
}

TestFlowDSLParser::ParallelClauseContext* TestFlowDSLParser::ParallelBlockContext::parallelClause(size_t i) {
  return getRuleContext<TestFlowDSLParser::ParallelClauseContext>(i);
}

std::vector<TestFlowDSLParser::FlowStmtContext *> TestFlowDSLParser::ParallelBlockContext::flowStmt() {
  return getRuleContexts<TestFlowDSLParser::FlowStmtContext>();
}

TestFlowDSLParser::FlowStmtContext* TestFlowDSLParser::ParallelBlockContext::flowStmt(size_t i) {
  return getRuleContext<TestFlowDSLParser::FlowStmtContext>(i);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::ParallelBlockContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::ParallelBlockContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleParallelBlock;
}


std::any TestFlowDSLParser::ParallelBlockContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitParallelBlock(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ParallelBlockContext* TestFlowDSLParser::parallelBlock() {
  ParallelBlockContext *_localctx = _tracker.createInstance<ParallelBlockContext>(_ctx, getState());
  enterRule(_localctx, 48, TestFlowDSLParser::RuleParallelBlock);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(460);
    match(TestFlowDSLParser::PARALLEL_KW);
    setState(462);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::IDENT) {
      setState(461);
      stepId();
    }
    setState(465);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(464);
      match(TestFlowDSLParser::STRING);
    }
    setState(477);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::WINDOW_KW)
      | (1ULL << TestFlowDSLParser::SYNC_KW)
      | (1ULL << TestFlowDSLParser::ITEM_KW))) != 0)) {
      setState(467);
      parallelClause();
      setState(474);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::WINDOW_KW)
        | (1ULL << TestFlowDSLParser::SYNC_KW)
        | (1ULL << TestFlowDSLParser::ITEM_KW)
        | (1ULL << TestFlowDSLParser::COMMA))) != 0)) {
        setState(469);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(468);
          match(TestFlowDSLParser::COMMA);
        }
        setState(471);
        parallelClause();
        setState(476);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
    }
    setState(479);
    match(TestFlowDSLParser::LBRACE);
    setState(481); 
    _errHandler->sync(this);
    _la = _input->LA(1);
    do {
      setState(480);
      flowStmt();
      setState(483); 
      _errHandler->sync(this);
      _la = _input->LA(1);
    } while (((((_la - 21) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 21)) & ((1ULL << (TestFlowDSLParser::TASK_KW - 21))
      | (1ULL << (TestFlowDSLParser::WAIT_KW - 21))
      | (1ULL << (TestFlowDSLParser::ASSERT_KW - 21))
      | (1ULL << (TestFlowDSLParser::PARALLEL_KW - 21))
      | (1ULL << (TestFlowDSLParser::IF_KW - 21))
      | (1ULL << (TestFlowDSLParser::OPTIONAL_KW - 21))
      | (1ULL << (TestFlowDSLParser::IDENT - 21)))) != 0));
    setState(485);
    match(TestFlowDSLParser::RBRACE);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ParallelClauseContext ------------------------------------------------------------------

TestFlowDSLParser::ParallelClauseContext::ParallelClauseContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::ParallelClauseContext::SYNC_KW() {
  return getToken(TestFlowDSLParser::SYNC_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelClauseContext::LTE() {
  return getToken(TestFlowDSLParser::LTE, 0);
}

std::vector<TestFlowDSLParser::DurationValContext *> TestFlowDSLParser::ParallelClauseContext::durationVal() {
  return getRuleContexts<TestFlowDSLParser::DurationValContext>();
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::ParallelClauseContext::durationVal(size_t i) {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::ParallelClauseContext::WINDOW_KW() {
  return getToken(TestFlowDSLParser::WINDOW_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelClauseContext::LBRACKET() {
  return getToken(TestFlowDSLParser::LBRACKET, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelClauseContext::COMMA() {
  return getToken(TestFlowDSLParser::COMMA, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelClauseContext::RBRACKET() {
  return getToken(TestFlowDSLParser::RBRACKET, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelClauseContext::AFTER_KW() {
  return getToken(TestFlowDSLParser::AFTER_KW, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::ParallelClauseContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelClauseContext::ITEM_KW() {
  return getToken(TestFlowDSLParser::ITEM_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelClauseContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}


size_t TestFlowDSLParser::ParallelClauseContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleParallelClause;
}


std::any TestFlowDSLParser::ParallelClauseContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitParallelClause(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ParallelClauseContext* TestFlowDSLParser::parallelClause() {
  ParallelClauseContext *_localctx = _tracker.createInstance<ParallelClauseContext>(_ctx, getState());
  enterRule(_localctx, 50, TestFlowDSLParser::RuleParallelClause);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(502);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::SYNC_KW: {
        enterOuterAlt(_localctx, 1);
        setState(487);
        match(TestFlowDSLParser::SYNC_KW);
        setState(488);
        match(TestFlowDSLParser::LTE);
        setState(489);
        durationVal();
        break;
      }

      case TestFlowDSLParser::WINDOW_KW: {
        enterOuterAlt(_localctx, 2);
        setState(490);
        match(TestFlowDSLParser::WINDOW_KW);
        setState(491);
        match(TestFlowDSLParser::LBRACKET);
        setState(492);
        durationVal();
        setState(493);
        match(TestFlowDSLParser::COMMA);
        setState(494);
        durationVal();
        setState(495);
        match(TestFlowDSLParser::RBRACKET);
        setState(498);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::AFTER_KW) {
          setState(496);
          match(TestFlowDSLParser::AFTER_KW);
          setState(497);
          stepId();
        }
        break;
      }

      case TestFlowDSLParser::ITEM_KW: {
        enterOuterAlt(_localctx, 3);
        setState(500);
        match(TestFlowDSLParser::ITEM_KW);
        setState(501);
        match(TestFlowDSLParser::STRING);
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- IfBlockContext ------------------------------------------------------------------

TestFlowDSLParser::IfBlockContext::IfBlockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::IfBlockContext::IF_KW() {
  return getToken(TestFlowDSLParser::IF_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::IfBlockContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::IfBlockContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::IfBlockContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}

tree::TerminalNode* TestFlowDSLParser::IfBlockContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::IfBlockContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::IfBlockContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

std::vector<TestFlowDSLParser::FlowStmtContext *> TestFlowDSLParser::IfBlockContext::flowStmt() {
  return getRuleContexts<TestFlowDSLParser::FlowStmtContext>();
}

TestFlowDSLParser::FlowStmtContext* TestFlowDSLParser::IfBlockContext::flowStmt(size_t i) {
  return getRuleContext<TestFlowDSLParser::FlowStmtContext>(i);
}

TestFlowDSLParser::ElseClauseContext* TestFlowDSLParser::IfBlockContext::elseClause() {
  return getRuleContext<TestFlowDSLParser::ElseClauseContext>(0);
}


size_t TestFlowDSLParser::IfBlockContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleIfBlock;
}


std::any TestFlowDSLParser::IfBlockContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitIfBlock(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::IfBlockContext* TestFlowDSLParser::ifBlock() {
  IfBlockContext *_localctx = _tracker.createInstance<IfBlockContext>(_ctx, getState());
  enterRule(_localctx, 52, TestFlowDSLParser::RuleIfBlock);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(504);
    match(TestFlowDSLParser::IF_KW);
    setState(506);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::IDENT) {
      setState(505);
      stepId();
    }
    setState(508);
    match(TestFlowDSLParser::LPAREN);
    setState(509);
    conditionExpr(0);
    setState(510);
    match(TestFlowDSLParser::RPAREN);
    setState(511);
    match(TestFlowDSLParser::LBRACE);
    setState(515);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (((((_la - 21) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 21)) & ((1ULL << (TestFlowDSLParser::TASK_KW - 21))
      | (1ULL << (TestFlowDSLParser::WAIT_KW - 21))
      | (1ULL << (TestFlowDSLParser::ASSERT_KW - 21))
      | (1ULL << (TestFlowDSLParser::PARALLEL_KW - 21))
      | (1ULL << (TestFlowDSLParser::IF_KW - 21))
      | (1ULL << (TestFlowDSLParser::OPTIONAL_KW - 21))
      | (1ULL << (TestFlowDSLParser::IDENT - 21)))) != 0)) {
      setState(512);
      flowStmt();
      setState(517);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(518);
    match(TestFlowDSLParser::RBRACE);
    setState(520);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::ELSE_KW) {
      setState(519);
      elseClause();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ElseClauseContext ------------------------------------------------------------------

TestFlowDSLParser::ElseClauseContext::ElseClauseContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::ElseClauseContext::ELSE_KW() {
  return getToken(TestFlowDSLParser::ELSE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::ElseClauseContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::ElseClauseContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

std::vector<TestFlowDSLParser::FlowStmtContext *> TestFlowDSLParser::ElseClauseContext::flowStmt() {
  return getRuleContexts<TestFlowDSLParser::FlowStmtContext>();
}

TestFlowDSLParser::FlowStmtContext* TestFlowDSLParser::ElseClauseContext::flowStmt(size_t i) {
  return getRuleContext<TestFlowDSLParser::FlowStmtContext>(i);
}

TestFlowDSLParser::IfBlockContext* TestFlowDSLParser::ElseClauseContext::ifBlock() {
  return getRuleContext<TestFlowDSLParser::IfBlockContext>(0);
}


size_t TestFlowDSLParser::ElseClauseContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleElseClause;
}


std::any TestFlowDSLParser::ElseClauseContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitElseClause(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ElseClauseContext* TestFlowDSLParser::elseClause() {
  ElseClauseContext *_localctx = _tracker.createInstance<ElseClauseContext>(_ctx, getState());
  enterRule(_localctx, 54, TestFlowDSLParser::RuleElseClause);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(533);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 79, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(522);
      match(TestFlowDSLParser::ELSE_KW);
      setState(523);
      match(TestFlowDSLParser::LBRACE);
      setState(527);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (((((_la - 21) & ~ 0x3fULL) == 0) &&
        ((1ULL << (_la - 21)) & ((1ULL << (TestFlowDSLParser::TASK_KW - 21))
        | (1ULL << (TestFlowDSLParser::WAIT_KW - 21))
        | (1ULL << (TestFlowDSLParser::ASSERT_KW - 21))
        | (1ULL << (TestFlowDSLParser::PARALLEL_KW - 21))
        | (1ULL << (TestFlowDSLParser::IF_KW - 21))
        | (1ULL << (TestFlowDSLParser::OPTIONAL_KW - 21))
        | (1ULL << (TestFlowDSLParser::IDENT - 21)))) != 0)) {
        setState(524);
        flowStmt();
        setState(529);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(530);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(531);
      match(TestFlowDSLParser::ELSE_KW);
      setState(532);
      ifBlock();
      break;
    }

    default:
      break;
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- OptionalBlockContext ------------------------------------------------------------------

TestFlowDSLParser::OptionalBlockContext::OptionalBlockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::OptionalBlockContext::OPTIONAL_KW() {
  return getToken(TestFlowDSLParser::OPTIONAL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::OptionalBlockContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

tree::TerminalNode* TestFlowDSLParser::OptionalBlockContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::OptionalBlockContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::OptionalBlockContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

std::vector<TestFlowDSLParser::FlowStmtContext *> TestFlowDSLParser::OptionalBlockContext::flowStmt() {
  return getRuleContexts<TestFlowDSLParser::FlowStmtContext>();
}

TestFlowDSLParser::FlowStmtContext* TestFlowDSLParser::OptionalBlockContext::flowStmt(size_t i) {
  return getRuleContext<TestFlowDSLParser::FlowStmtContext>(i);
}


size_t TestFlowDSLParser::OptionalBlockContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleOptionalBlock;
}


std::any TestFlowDSLParser::OptionalBlockContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitOptionalBlock(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::OptionalBlockContext* TestFlowDSLParser::optionalBlock() {
  OptionalBlockContext *_localctx = _tracker.createInstance<OptionalBlockContext>(_ctx, getState());
  enterRule(_localctx, 56, TestFlowDSLParser::RuleOptionalBlock);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(535);
    match(TestFlowDSLParser::OPTIONAL_KW);
    setState(537);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::IDENT) {
      setState(536);
      stepId();
    }
    setState(539);
    match(TestFlowDSLParser::STRING);
    setState(540);
    match(TestFlowDSLParser::LBRACE);
    setState(542); 
    _errHandler->sync(this);
    _la = _input->LA(1);
    do {
      setState(541);
      flowStmt();
      setState(544); 
      _errHandler->sync(this);
      _la = _input->LA(1);
    } while (((((_la - 21) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 21)) & ((1ULL << (TestFlowDSLParser::TASK_KW - 21))
      | (1ULL << (TestFlowDSLParser::WAIT_KW - 21))
      | (1ULL << (TestFlowDSLParser::ASSERT_KW - 21))
      | (1ULL << (TestFlowDSLParser::PARALLEL_KW - 21))
      | (1ULL << (TestFlowDSLParser::IF_KW - 21))
      | (1ULL << (TestFlowDSLParser::OPTIONAL_KW - 21))
      | (1ULL << (TestFlowDSLParser::IDENT - 21)))) != 0));
    setState(546);
    match(TestFlowDSLParser::RBRACE);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ConditionExprContext ------------------------------------------------------------------

TestFlowDSLParser::ConditionExprContext::ConditionExprContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}


size_t TestFlowDSLParser::ConditionExprContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleConditionExpr;
}

void TestFlowDSLParser::ConditionExprContext::copyFrom(ConditionExprContext *ctx) {
  ParserRuleContext::copyFrom(ctx);
}

//----------------- CondOrContext ------------------------------------------------------------------

std::vector<TestFlowDSLParser::ConditionExprContext *> TestFlowDSLParser::CondOrContext::conditionExpr() {
  return getRuleContexts<TestFlowDSLParser::ConditionExprContext>();
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::CondOrContext::conditionExpr(size_t i) {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::CondOrContext::OR() {
  return getToken(TestFlowDSLParser::OR, 0);
}

TestFlowDSLParser::CondOrContext::CondOrContext(ConditionExprContext *ctx) { copyFrom(ctx); }


std::any TestFlowDSLParser::CondOrContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitCondOr(this);
  else
    return visitor->visitChildren(this);
}
//----------------- CondAndContext ------------------------------------------------------------------

std::vector<TestFlowDSLParser::ConditionExprContext *> TestFlowDSLParser::CondAndContext::conditionExpr() {
  return getRuleContexts<TestFlowDSLParser::ConditionExprContext>();
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::CondAndContext::conditionExpr(size_t i) {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::CondAndContext::AND() {
  return getToken(TestFlowDSLParser::AND, 0);
}

TestFlowDSLParser::CondAndContext::CondAndContext(ConditionExprContext *ctx) { copyFrom(ctx); }


std::any TestFlowDSLParser::CondAndContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitCondAnd(this);
  else
    return visitor->visitChildren(this);
}
//----------------- CondAtomContext ------------------------------------------------------------------

TestFlowDSLParser::AtomicConditionContext* TestFlowDSLParser::CondAtomContext::atomicCondition() {
  return getRuleContext<TestFlowDSLParser::AtomicConditionContext>(0);
}

TestFlowDSLParser::CondAtomContext::CondAtomContext(ConditionExprContext *ctx) { copyFrom(ctx); }


std::any TestFlowDSLParser::CondAtomContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitCondAtom(this);
  else
    return visitor->visitChildren(this);
}
//----------------- CondParenContext ------------------------------------------------------------------

tree::TerminalNode* TestFlowDSLParser::CondParenContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::CondParenContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::CondParenContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}

TestFlowDSLParser::CondParenContext::CondParenContext(ConditionExprContext *ctx) { copyFrom(ctx); }


std::any TestFlowDSLParser::CondParenContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitCondParen(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::conditionExpr() {
   return conditionExpr(0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::conditionExpr(int precedence) {
  ParserRuleContext *parentContext = _ctx;
  size_t parentState = getState();
  TestFlowDSLParser::ConditionExprContext *_localctx = _tracker.createInstance<ConditionExprContext>(_ctx, parentState);
  TestFlowDSLParser::ConditionExprContext *previousContext = _localctx;
  (void)previousContext; // Silence compiler, in case the context is not used by generated code.
  size_t startState = 58;
  enterRecursionRule(_localctx, 58, TestFlowDSLParser::RuleConditionExpr, precedence);

    

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    unrollRecursionContexts(parentContext);
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(554);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::LPAREN: {
        _localctx = _tracker.createInstance<CondParenContext>(_localctx);
        _ctx = _localctx;
        previousContext = _localctx;

        setState(549);
        match(TestFlowDSLParser::LPAREN);
        setState(550);
        conditionExpr(0);
        setState(551);
        match(TestFlowDSLParser::RPAREN);
        break;
      }

      case TestFlowDSLParser::ABS_DIFF_KW:
      case TestFlowDSLParser::RESOURCE_PATH:
      case TestFlowDSLParser::PARAM_REF: {
        _localctx = _tracker.createInstance<CondAtomContext>(_localctx);
        _ctx = _localctx;
        previousContext = _localctx;
        setState(553);
        atomicCondition();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    _ctx->stop = _input->LT(-1);
    setState(564);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 84, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        setState(562);
        _errHandler->sync(this);
        switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 83, _ctx)) {
        case 1: {
          auto newContext = _tracker.createInstance<CondAndContext>(_tracker.createInstance<ConditionExprContext>(parentContext, parentState));
          _localctx = newContext;
          pushNewRecursionContext(newContext, startState, RuleConditionExpr);
          setState(556);

          if (!(precpred(_ctx, 4))) throw FailedPredicateException(this, "precpred(_ctx, 4)");
          setState(557);
          match(TestFlowDSLParser::AND);
          setState(558);
          conditionExpr(5);
          break;
        }

        case 2: {
          auto newContext = _tracker.createInstance<CondOrContext>(_tracker.createInstance<ConditionExprContext>(parentContext, parentState));
          _localctx = newContext;
          pushNewRecursionContext(newContext, startState, RuleConditionExpr);
          setState(559);

          if (!(precpred(_ctx, 3))) throw FailedPredicateException(this, "precpred(_ctx, 3)");
          setState(560);
          match(TestFlowDSLParser::OR);
          setState(561);
          conditionExpr(4);
          break;
        }

        default:
          break;
        } 
      }
      setState(566);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 84, _ctx);
    }
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }
  return _localctx;
}

//----------------- AtomicConditionContext ------------------------------------------------------------------

TestFlowDSLParser::AtomicConditionContext::AtomicConditionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}


size_t TestFlowDSLParser::AtomicConditionContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleAtomicCondition;
}

void TestFlowDSLParser::AtomicConditionContext::copyFrom(AtomicConditionContext *ctx) {
  ParserRuleContext::copyFrom(ctx);
}

//----------------- CondAbsDiffContext ------------------------------------------------------------------

tree::TerminalNode* TestFlowDSLParser::CondAbsDiffContext::ABS_DIFF_KW() {
  return getToken(TestFlowDSLParser::ABS_DIFF_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::CondAbsDiffContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

std::vector<TestFlowDSLParser::ExprOperandContext *> TestFlowDSLParser::CondAbsDiffContext::exprOperand() {
  return getRuleContexts<TestFlowDSLParser::ExprOperandContext>();
}

TestFlowDSLParser::ExprOperandContext* TestFlowDSLParser::CondAbsDiffContext::exprOperand(size_t i) {
  return getRuleContext<TestFlowDSLParser::ExprOperandContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::CondAbsDiffContext::COMMA() {
  return getToken(TestFlowDSLParser::COMMA, 0);
}

tree::TerminalNode* TestFlowDSLParser::CondAbsDiffContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}

tree::TerminalNode* TestFlowDSLParser::CondAbsDiffContext::LTE() {
  return getToken(TestFlowDSLParser::LTE, 0);
}

TestFlowDSLParser::ScalarNumberContext* TestFlowDSLParser::CondAbsDiffContext::scalarNumber() {
  return getRuleContext<TestFlowDSLParser::ScalarNumberContext>(0);
}

TestFlowDSLParser::CondAbsDiffContext::CondAbsDiffContext(AtomicConditionContext *ctx) { copyFrom(ctx); }


std::any TestFlowDSLParser::CondAbsDiffContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitCondAbsDiff(this);
  else
    return visitor->visitChildren(this);
}
//----------------- CondCompareContext ------------------------------------------------------------------

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::CondCompareContext::pathExpr() {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(0);
}

TestFlowDSLParser::CompareOpContext* TestFlowDSLParser::CondCompareContext::compareOp() {
  return getRuleContext<TestFlowDSLParser::CompareOpContext>(0);
}

TestFlowDSLParser::ExprOperandContext* TestFlowDSLParser::CondCompareContext::exprOperand() {
  return getRuleContext<TestFlowDSLParser::ExprOperandContext>(0);
}

TestFlowDSLParser::CondCompareContext::CondCompareContext(AtomicConditionContext *ctx) { copyFrom(ctx); }


std::any TestFlowDSLParser::CondCompareContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitCondCompare(this);
  else
    return visitor->visitChildren(this);
}
TestFlowDSLParser::AtomicConditionContext* TestFlowDSLParser::atomicCondition() {
  AtomicConditionContext *_localctx = _tracker.createInstance<AtomicConditionContext>(_ctx, getState());
  enterRule(_localctx, 60, TestFlowDSLParser::RuleAtomicCondition);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(580);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::ABS_DIFF_KW: {
        _localctx = _tracker.createInstance<TestFlowDSLParser::CondAbsDiffContext>(_localctx);
        enterOuterAlt(_localctx, 1);
        setState(567);
        match(TestFlowDSLParser::ABS_DIFF_KW);
        setState(568);
        match(TestFlowDSLParser::LPAREN);
        setState(569);
        exprOperand();
        setState(570);
        match(TestFlowDSLParser::COMMA);
        setState(571);
        exprOperand();
        setState(572);
        match(TestFlowDSLParser::RPAREN);
        setState(573);
        match(TestFlowDSLParser::LTE);
        setState(574);
        scalarNumber();
        break;
      }

      case TestFlowDSLParser::RESOURCE_PATH:
      case TestFlowDSLParser::PARAM_REF: {
        _localctx = _tracker.createInstance<TestFlowDSLParser::CondCompareContext>(_localctx);
        enterOuterAlt(_localctx, 2);
        setState(576);
        pathExpr();
        setState(577);
        compareOp();
        setState(578);
        exprOperand();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ExprOperandContext ------------------------------------------------------------------

TestFlowDSLParser::ExprOperandContext::ExprOperandContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::ExprOperandContext::pathExpr() {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(0);
}

TestFlowDSLParser::LiteralValueContext* TestFlowDSLParser::ExprOperandContext::literalValue() {
  return getRuleContext<TestFlowDSLParser::LiteralValueContext>(0);
}


size_t TestFlowDSLParser::ExprOperandContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleExprOperand;
}


std::any TestFlowDSLParser::ExprOperandContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitExprOperand(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ExprOperandContext* TestFlowDSLParser::exprOperand() {
  ExprOperandContext *_localctx = _tracker.createInstance<ExprOperandContext>(_ctx, getState());
  enterRule(_localctx, 62, TestFlowDSLParser::RuleExprOperand);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(584);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 86, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(582);
      pathExpr();
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(583);
      literalValue();
      break;
    }

    default:
      break;
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- CompareOpContext ------------------------------------------------------------------

TestFlowDSLParser::CompareOpContext::CompareOpContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::CompareOpContext::EQEQ() {
  return getToken(TestFlowDSLParser::EQEQ, 0);
}

tree::TerminalNode* TestFlowDSLParser::CompareOpContext::EQ() {
  return getToken(TestFlowDSLParser::EQ, 0);
}

tree::TerminalNode* TestFlowDSLParser::CompareOpContext::NEQ() {
  return getToken(TestFlowDSLParser::NEQ, 0);
}

tree::TerminalNode* TestFlowDSLParser::CompareOpContext::GTE() {
  return getToken(TestFlowDSLParser::GTE, 0);
}

tree::TerminalNode* TestFlowDSLParser::CompareOpContext::LTE() {
  return getToken(TestFlowDSLParser::LTE, 0);
}

tree::TerminalNode* TestFlowDSLParser::CompareOpContext::GT() {
  return getToken(TestFlowDSLParser::GT, 0);
}

tree::TerminalNode* TestFlowDSLParser::CompareOpContext::LT() {
  return getToken(TestFlowDSLParser::LT, 0);
}

tree::TerminalNode* TestFlowDSLParser::CompareOpContext::CONTAINS_KW() {
  return getToken(TestFlowDSLParser::CONTAINS_KW, 0);
}


size_t TestFlowDSLParser::CompareOpContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleCompareOp;
}


std::any TestFlowDSLParser::CompareOpContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitCompareOp(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::CompareOpContext* TestFlowDSLParser::compareOp() {
  CompareOpContext *_localctx = _tracker.createInstance<CompareOpContext>(_ctx, getState());
  enterRule(_localctx, 64, TestFlowDSLParser::RuleCompareOp);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(586);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::CONTAINS_KW)
      | (1ULL << TestFlowDSLParser::EQEQ)
      | (1ULL << TestFlowDSLParser::NEQ)
      | (1ULL << TestFlowDSLParser::GTE)
      | (1ULL << TestFlowDSLParser::LTE)
      | (1ULL << TestFlowDSLParser::EQ)
      | (1ULL << TestFlowDSLParser::GT)
      | (1ULL << TestFlowDSLParser::LT))) != 0))) {
    _errHandler->recoverInline(this);
    }
    else {
      _errHandler->reportMatch(this);
      consume();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- StepIdContext ------------------------------------------------------------------

TestFlowDSLParser::StepIdContext::StepIdContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::StepIdContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}


size_t TestFlowDSLParser::StepIdContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleStepId;
}


std::any TestFlowDSLParser::StepIdContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitStepId(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::stepId() {
  StepIdContext *_localctx = _tracker.createInstance<StepIdContext>(_ctx, getState());
  enterRule(_localctx, 66, TestFlowDSLParser::RuleStepId);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(588);
    match(TestFlowDSLParser::IDENT);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- PathExprContext ------------------------------------------------------------------

TestFlowDSLParser::PathExprContext::PathExprContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::PathExprContext::RESOURCE_PATH() {
  return getToken(TestFlowDSLParser::RESOURCE_PATH, 0);
}

tree::TerminalNode* TestFlowDSLParser::PathExprContext::PARAM_REF() {
  return getToken(TestFlowDSLParser::PARAM_REF, 0);
}


size_t TestFlowDSLParser::PathExprContext::getRuleIndex() const {
  return TestFlowDSLParser::RulePathExpr;
}


std::any TestFlowDSLParser::PathExprContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitPathExpr(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::pathExpr() {
  PathExprContext *_localctx = _tracker.createInstance<PathExprContext>(_ctx, getState());
  enterRule(_localctx, 68, TestFlowDSLParser::RulePathExpr);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(590);
    _la = _input->LA(1);
    if (!(_la == TestFlowDSLParser::RESOURCE_PATH

    || _la == TestFlowDSLParser::PARAM_REF)) {
    _errHandler->recoverInline(this);
    }
    else {
      _errHandler->reportMatch(this);
      consume();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- DurationValContext ------------------------------------------------------------------

TestFlowDSLParser::DurationValContext::DurationValContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::DurationValContext::DURATION_LIT() {
  return getToken(TestFlowDSLParser::DURATION_LIT, 0);
}

tree::TerminalNode* TestFlowDSLParser::DurationValContext::PARAM_DURATION_LIT() {
  return getToken(TestFlowDSLParser::PARAM_DURATION_LIT, 0);
}

tree::TerminalNode* TestFlowDSLParser::DurationValContext::PARAM_REF() {
  return getToken(TestFlowDSLParser::PARAM_REF, 0);
}

tree::TerminalNode* TestFlowDSLParser::DurationValContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}

tree::TerminalNode* TestFlowDSLParser::DurationValContext::INTEGER() {
  return getToken(TestFlowDSLParser::INTEGER, 0);
}


size_t TestFlowDSLParser::DurationValContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleDurationVal;
}


std::any TestFlowDSLParser::DurationValContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitDurationVal(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::durationVal() {
  DurationValContext *_localctx = _tracker.createInstance<DurationValContext>(_ctx, getState());
  enterRule(_localctx, 70, TestFlowDSLParser::RuleDurationVal);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(592);
    _la = _input->LA(1);
    if (!(((((_la - 64) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 64)) & ((1ULL << (TestFlowDSLParser::PARAM_DURATION_LIT - 64))
      | (1ULL << (TestFlowDSLParser::PARAM_REF - 64))
      | (1ULL << (TestFlowDSLParser::DURATION_LIT - 64))
      | (1ULL << (TestFlowDSLParser::INTEGER - 64))
      | (1ULL << (TestFlowDSLParser::IDENT - 64)))) != 0))) {
    _errHandler->recoverInline(this);
    }
    else {
      _errHandler->reportMatch(this);
      consume();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ScalarNumberContext ------------------------------------------------------------------

TestFlowDSLParser::ScalarNumberContext::ScalarNumberContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::ScalarNumberContext::FLOAT() {
  return getToken(TestFlowDSLParser::FLOAT, 0);
}

tree::TerminalNode* TestFlowDSLParser::ScalarNumberContext::INTEGER() {
  return getToken(TestFlowDSLParser::INTEGER, 0);
}

tree::TerminalNode* TestFlowDSLParser::ScalarNumberContext::PARAM_REF() {
  return getToken(TestFlowDSLParser::PARAM_REF, 0);
}

tree::TerminalNode* TestFlowDSLParser::ScalarNumberContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}


size_t TestFlowDSLParser::ScalarNumberContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleScalarNumber;
}


std::any TestFlowDSLParser::ScalarNumberContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitScalarNumber(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ScalarNumberContext* TestFlowDSLParser::scalarNumber() {
  ScalarNumberContext *_localctx = _tracker.createInstance<ScalarNumberContext>(_ctx, getState());
  enterRule(_localctx, 72, TestFlowDSLParser::RuleScalarNumber);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(594);
    _la = _input->LA(1);
    if (!(((((_la - 65) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 65)) & ((1ULL << (TestFlowDSLParser::PARAM_REF - 65))
      | (1ULL << (TestFlowDSLParser::FLOAT - 65))
      | (1ULL << (TestFlowDSLParser::INTEGER - 65))
      | (1ULL << (TestFlowDSLParser::IDENT - 65)))) != 0))) {
    _errHandler->recoverInline(this);
    }
    else {
      _errHandler->reportMatch(this);
      consume();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- JsonObjectContext ------------------------------------------------------------------

TestFlowDSLParser::JsonObjectContext::JsonObjectContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::JsonObjectContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonObjectContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

std::vector<TestFlowDSLParser::JsonPairContext *> TestFlowDSLParser::JsonObjectContext::jsonPair() {
  return getRuleContexts<TestFlowDSLParser::JsonPairContext>();
}

TestFlowDSLParser::JsonPairContext* TestFlowDSLParser::JsonObjectContext::jsonPair(size_t i) {
  return getRuleContext<TestFlowDSLParser::JsonPairContext>(i);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::JsonObjectContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::JsonObjectContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::JsonObjectContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleJsonObject;
}


std::any TestFlowDSLParser::JsonObjectContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitJsonObject(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::JsonObjectContext* TestFlowDSLParser::jsonObject() {
  JsonObjectContext *_localctx = _tracker.createInstance<JsonObjectContext>(_ctx, getState());
  enterRule(_localctx, 74, TestFlowDSLParser::RuleJsonObject);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(596);
    match(TestFlowDSLParser::LBRACE);
    setState(608);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::CASE_KW)
      | (1ULL << TestFlowDSLParser::ROLE_KW)
      | (1ULL << TestFlowDSLParser::PARAM_KW)
      | (1ULL << TestFlowDSLParser::SETUP_KW)
      | (1ULL << TestFlowDSLParser::PHASE_KW)
      | (1ULL << TestFlowDSLParser::CLEANUP_KW)
      | (1ULL << TestFlowDSLParser::BUDGET_KW)
      | (1ULL << TestFlowDSLParser::TARGET_KW)
      | (1ULL << TestFlowDSLParser::HOST_KW)
      | (1ULL << TestFlowDSLParser::SUBSCRIBE_KW)
      | (1ULL << TestFlowDSLParser::FROM_KW)
      | (1ULL << TestFlowDSLParser::PERIOD_KW)
      | (1ULL << TestFlowDSLParser::START_KW)
      | (1ULL << TestFlowDSLParser::BEFORE_KW)
      | (1ULL << TestFlowDSLParser::DURATION_KW)
      | (1ULL << TestFlowDSLParser::SETUP_BUDGET_KW)
      | (1ULL << TestFlowDSLParser::UNTIL_KW)
      | (1ULL << TestFlowDSLParser::WHEN_KW)
      | (1ULL << TestFlowDSLParser::DELAY_KW)
      | (1ULL << TestFlowDSLParser::RETRIEVE_KW)
      | (1ULL << TestFlowDSLParser::TASK_KW)
      | (1ULL << TestFlowDSLParser::ON_KW)
      | (1ULL << TestFlowDSLParser::WINDOW_KW)
      | (1ULL << TestFlowDSLParser::AFTER_KW)
      | (1ULL << TestFlowDSLParser::SYNC_KW)
      | (1ULL << TestFlowDSLParser::ITEM_KW)
      | (1ULL << TestFlowDSLParser::EXEC_KW)
      | (1ULL << TestFlowDSLParser::WITH_KW)
      | (1ULL << TestFlowDSLParser::GUARD_KW)
      | (1ULL << TestFlowDSLParser::WAIT_KW)
      | (1ULL << TestFlowDSLParser::TIMEOUT_KW)
      | (1ULL << TestFlowDSLParser::ASSERT_KW)
      | (1ULL << TestFlowDSLParser::WITHIN_KW)
      | (1ULL << TestFlowDSLParser::HOLD_KW)
      | (1ULL << TestFlowDSLParser::OBSERVE_KW)
      | (1ULL << TestFlowDSLParser::PARALLEL_KW)
      | (1ULL << TestFlowDSLParser::IF_KW)
      | (1ULL << TestFlowDSLParser::ELSE_KW)
      | (1ULL << TestFlowDSLParser::OPTIONAL_KW)
      | (1ULL << TestFlowDSLParser::ABS_DIFF_KW)
      | (1ULL << TestFlowDSLParser::CONTAINS_KW))) != 0) || _la == TestFlowDSLParser::STRING

    || _la == TestFlowDSLParser::IDENT) {
      setState(597);
      jsonPair();
      setState(602);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 87, _ctx);
      while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
        if (alt == 1) {
          setState(598);
          match(TestFlowDSLParser::COMMA);
          setState(599);
          jsonPair(); 
        }
        setState(604);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 87, _ctx);
      }
      setState(606);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COMMA) {
        setState(605);
        match(TestFlowDSLParser::COMMA);
      }
    }
    setState(610);
    match(TestFlowDSLParser::RBRACE);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- JsonPairContext ------------------------------------------------------------------

TestFlowDSLParser::JsonPairContext::JsonPairContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::JsonKeyContext* TestFlowDSLParser::JsonPairContext::jsonKey() {
  return getRuleContext<TestFlowDSLParser::JsonKeyContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::JsonPairContext::COLON() {
  return getToken(TestFlowDSLParser::COLON, 0);
}

TestFlowDSLParser::JsonValueContext* TestFlowDSLParser::JsonPairContext::jsonValue() {
  return getRuleContext<TestFlowDSLParser::JsonValueContext>(0);
}


size_t TestFlowDSLParser::JsonPairContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleJsonPair;
}


std::any TestFlowDSLParser::JsonPairContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitJsonPair(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::JsonPairContext* TestFlowDSLParser::jsonPair() {
  JsonPairContext *_localctx = _tracker.createInstance<JsonPairContext>(_ctx, getState());
  enterRule(_localctx, 76, TestFlowDSLParser::RuleJsonPair);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(612);
    jsonKey();
    setState(613);
    match(TestFlowDSLParser::COLON);
    setState(614);
    jsonValue();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- JsonKeyContext ------------------------------------------------------------------

TestFlowDSLParser::JsonKeyContext::JsonKeyContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::CASE_KW() {
  return getToken(TestFlowDSLParser::CASE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::ROLE_KW() {
  return getToken(TestFlowDSLParser::ROLE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::PARAM_KW() {
  return getToken(TestFlowDSLParser::PARAM_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::SETUP_KW() {
  return getToken(TestFlowDSLParser::SETUP_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::PHASE_KW() {
  return getToken(TestFlowDSLParser::PHASE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::CLEANUP_KW() {
  return getToken(TestFlowDSLParser::CLEANUP_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::BUDGET_KW() {
  return getToken(TestFlowDSLParser::BUDGET_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::TARGET_KW() {
  return getToken(TestFlowDSLParser::TARGET_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::HOST_KW() {
  return getToken(TestFlowDSLParser::HOST_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::SUBSCRIBE_KW() {
  return getToken(TestFlowDSLParser::SUBSCRIBE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::FROM_KW() {
  return getToken(TestFlowDSLParser::FROM_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::PERIOD_KW() {
  return getToken(TestFlowDSLParser::PERIOD_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::START_KW() {
  return getToken(TestFlowDSLParser::START_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::BEFORE_KW() {
  return getToken(TestFlowDSLParser::BEFORE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::DURATION_KW() {
  return getToken(TestFlowDSLParser::DURATION_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::SETUP_BUDGET_KW() {
  return getToken(TestFlowDSLParser::SETUP_BUDGET_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::UNTIL_KW() {
  return getToken(TestFlowDSLParser::UNTIL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::WHEN_KW() {
  return getToken(TestFlowDSLParser::WHEN_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::DELAY_KW() {
  return getToken(TestFlowDSLParser::DELAY_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::RETRIEVE_KW() {
  return getToken(TestFlowDSLParser::RETRIEVE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::TASK_KW() {
  return getToken(TestFlowDSLParser::TASK_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::ON_KW() {
  return getToken(TestFlowDSLParser::ON_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::WINDOW_KW() {
  return getToken(TestFlowDSLParser::WINDOW_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::AFTER_KW() {
  return getToken(TestFlowDSLParser::AFTER_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::SYNC_KW() {
  return getToken(TestFlowDSLParser::SYNC_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::ITEM_KW() {
  return getToken(TestFlowDSLParser::ITEM_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::EXEC_KW() {
  return getToken(TestFlowDSLParser::EXEC_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::WITH_KW() {
  return getToken(TestFlowDSLParser::WITH_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::GUARD_KW() {
  return getToken(TestFlowDSLParser::GUARD_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::WAIT_KW() {
  return getToken(TestFlowDSLParser::WAIT_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::TIMEOUT_KW() {
  return getToken(TestFlowDSLParser::TIMEOUT_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::ASSERT_KW() {
  return getToken(TestFlowDSLParser::ASSERT_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::WITHIN_KW() {
  return getToken(TestFlowDSLParser::WITHIN_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::HOLD_KW() {
  return getToken(TestFlowDSLParser::HOLD_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::OBSERVE_KW() {
  return getToken(TestFlowDSLParser::OBSERVE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::PARALLEL_KW() {
  return getToken(TestFlowDSLParser::PARALLEL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::IF_KW() {
  return getToken(TestFlowDSLParser::IF_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::ELSE_KW() {
  return getToken(TestFlowDSLParser::ELSE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::OPTIONAL_KW() {
  return getToken(TestFlowDSLParser::OPTIONAL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::ABS_DIFF_KW() {
  return getToken(TestFlowDSLParser::ABS_DIFF_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::CONTAINS_KW() {
  return getToken(TestFlowDSLParser::CONTAINS_KW, 0);
}


size_t TestFlowDSLParser::JsonKeyContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleJsonKey;
}


std::any TestFlowDSLParser::JsonKeyContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitJsonKey(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::JsonKeyContext* TestFlowDSLParser::jsonKey() {
  JsonKeyContext *_localctx = _tracker.createInstance<JsonKeyContext>(_ctx, getState());
  enterRule(_localctx, 78, TestFlowDSLParser::RuleJsonKey);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(616);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::CASE_KW)
      | (1ULL << TestFlowDSLParser::ROLE_KW)
      | (1ULL << TestFlowDSLParser::PARAM_KW)
      | (1ULL << TestFlowDSLParser::SETUP_KW)
      | (1ULL << TestFlowDSLParser::PHASE_KW)
      | (1ULL << TestFlowDSLParser::CLEANUP_KW)
      | (1ULL << TestFlowDSLParser::BUDGET_KW)
      | (1ULL << TestFlowDSLParser::TARGET_KW)
      | (1ULL << TestFlowDSLParser::HOST_KW)
      | (1ULL << TestFlowDSLParser::SUBSCRIBE_KW)
      | (1ULL << TestFlowDSLParser::FROM_KW)
      | (1ULL << TestFlowDSLParser::PERIOD_KW)
      | (1ULL << TestFlowDSLParser::START_KW)
      | (1ULL << TestFlowDSLParser::BEFORE_KW)
      | (1ULL << TestFlowDSLParser::DURATION_KW)
      | (1ULL << TestFlowDSLParser::SETUP_BUDGET_KW)
      | (1ULL << TestFlowDSLParser::UNTIL_KW)
      | (1ULL << TestFlowDSLParser::WHEN_KW)
      | (1ULL << TestFlowDSLParser::DELAY_KW)
      | (1ULL << TestFlowDSLParser::RETRIEVE_KW)
      | (1ULL << TestFlowDSLParser::TASK_KW)
      | (1ULL << TestFlowDSLParser::ON_KW)
      | (1ULL << TestFlowDSLParser::WINDOW_KW)
      | (1ULL << TestFlowDSLParser::AFTER_KW)
      | (1ULL << TestFlowDSLParser::SYNC_KW)
      | (1ULL << TestFlowDSLParser::ITEM_KW)
      | (1ULL << TestFlowDSLParser::EXEC_KW)
      | (1ULL << TestFlowDSLParser::WITH_KW)
      | (1ULL << TestFlowDSLParser::GUARD_KW)
      | (1ULL << TestFlowDSLParser::WAIT_KW)
      | (1ULL << TestFlowDSLParser::TIMEOUT_KW)
      | (1ULL << TestFlowDSLParser::ASSERT_KW)
      | (1ULL << TestFlowDSLParser::WITHIN_KW)
      | (1ULL << TestFlowDSLParser::HOLD_KW)
      | (1ULL << TestFlowDSLParser::OBSERVE_KW)
      | (1ULL << TestFlowDSLParser::PARALLEL_KW)
      | (1ULL << TestFlowDSLParser::IF_KW)
      | (1ULL << TestFlowDSLParser::ELSE_KW)
      | (1ULL << TestFlowDSLParser::OPTIONAL_KW)
      | (1ULL << TestFlowDSLParser::ABS_DIFF_KW)
      | (1ULL << TestFlowDSLParser::CONTAINS_KW))) != 0) || _la == TestFlowDSLParser::STRING

    || _la == TestFlowDSLParser::IDENT)) {
    _errHandler->recoverInline(this);
    }
    else {
      _errHandler->reportMatch(this);
      consume();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- JsonValueContext ------------------------------------------------------------------

TestFlowDSLParser::JsonValueContext::JsonValueContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::DURATION_LIT() {
  return getToken(TestFlowDSLParser::DURATION_LIT, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::PARAM_DURATION_LIT() {
  return getToken(TestFlowDSLParser::PARAM_DURATION_LIT, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::FLOAT() {
  return getToken(TestFlowDSLParser::FLOAT, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::INTEGER() {
  return getToken(TestFlowDSLParser::INTEGER, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::TRUE_KW() {
  return getToken(TestFlowDSLParser::TRUE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::FALSE_KW() {
  return getToken(TestFlowDSLParser::FALSE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::NULL_KW() {
  return getToken(TestFlowDSLParser::NULL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::PARAM_REF() {
  return getToken(TestFlowDSLParser::PARAM_REF, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::RESOURCE_PATH() {
  return getToken(TestFlowDSLParser::RESOURCE_PATH, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}

TestFlowDSLParser::JsonObjectContext* TestFlowDSLParser::JsonValueContext::jsonObject() {
  return getRuleContext<TestFlowDSLParser::JsonObjectContext>(0);
}

TestFlowDSLParser::JsonArrayContext* TestFlowDSLParser::JsonValueContext::jsonArray() {
  return getRuleContext<TestFlowDSLParser::JsonArrayContext>(0);
}


size_t TestFlowDSLParser::JsonValueContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleJsonValue;
}


std::any TestFlowDSLParser::JsonValueContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitJsonValue(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::JsonValueContext* TestFlowDSLParser::jsonValue() {
  JsonValueContext *_localctx = _tracker.createInstance<JsonValueContext>(_ctx, getState());
  enterRule(_localctx, 80, TestFlowDSLParser::RuleJsonValue);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(631);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STRING: {
        enterOuterAlt(_localctx, 1);
        setState(618);
        match(TestFlowDSLParser::STRING);
        break;
      }

      case TestFlowDSLParser::DURATION_LIT: {
        enterOuterAlt(_localctx, 2);
        setState(619);
        match(TestFlowDSLParser::DURATION_LIT);
        break;
      }

      case TestFlowDSLParser::PARAM_DURATION_LIT: {
        enterOuterAlt(_localctx, 3);
        setState(620);
        match(TestFlowDSLParser::PARAM_DURATION_LIT);
        break;
      }

      case TestFlowDSLParser::FLOAT: {
        enterOuterAlt(_localctx, 4);
        setState(621);
        match(TestFlowDSLParser::FLOAT);
        break;
      }

      case TestFlowDSLParser::INTEGER: {
        enterOuterAlt(_localctx, 5);
        setState(622);
        match(TestFlowDSLParser::INTEGER);
        break;
      }

      case TestFlowDSLParser::TRUE_KW: {
        enterOuterAlt(_localctx, 6);
        setState(623);
        match(TestFlowDSLParser::TRUE_KW);
        break;
      }

      case TestFlowDSLParser::FALSE_KW: {
        enterOuterAlt(_localctx, 7);
        setState(624);
        match(TestFlowDSLParser::FALSE_KW);
        break;
      }

      case TestFlowDSLParser::NULL_KW: {
        enterOuterAlt(_localctx, 8);
        setState(625);
        match(TestFlowDSLParser::NULL_KW);
        break;
      }

      case TestFlowDSLParser::PARAM_REF: {
        enterOuterAlt(_localctx, 9);
        setState(626);
        match(TestFlowDSLParser::PARAM_REF);
        break;
      }

      case TestFlowDSLParser::RESOURCE_PATH: {
        enterOuterAlt(_localctx, 10);
        setState(627);
        match(TestFlowDSLParser::RESOURCE_PATH);
        break;
      }

      case TestFlowDSLParser::IDENT: {
        enterOuterAlt(_localctx, 11);
        setState(628);
        match(TestFlowDSLParser::IDENT);
        break;
      }

      case TestFlowDSLParser::LBRACE: {
        enterOuterAlt(_localctx, 12);
        setState(629);
        jsonObject();
        break;
      }

      case TestFlowDSLParser::LBRACKET: {
        enterOuterAlt(_localctx, 13);
        setState(630);
        jsonArray();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- JsonArrayContext ------------------------------------------------------------------

TestFlowDSLParser::JsonArrayContext::JsonArrayContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::JsonArrayContext::LBRACKET() {
  return getToken(TestFlowDSLParser::LBRACKET, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonArrayContext::RBRACKET() {
  return getToken(TestFlowDSLParser::RBRACKET, 0);
}

std::vector<TestFlowDSLParser::JsonValueContext *> TestFlowDSLParser::JsonArrayContext::jsonValue() {
  return getRuleContexts<TestFlowDSLParser::JsonValueContext>();
}

TestFlowDSLParser::JsonValueContext* TestFlowDSLParser::JsonArrayContext::jsonValue(size_t i) {
  return getRuleContext<TestFlowDSLParser::JsonValueContext>(i);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::JsonArrayContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::JsonArrayContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::JsonArrayContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleJsonArray;
}


std::any TestFlowDSLParser::JsonArrayContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitJsonArray(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::JsonArrayContext* TestFlowDSLParser::jsonArray() {
  JsonArrayContext *_localctx = _tracker.createInstance<JsonArrayContext>(_ctx, getState());
  enterRule(_localctx, 82, TestFlowDSLParser::RuleJsonArray);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    size_t alt;
    enterOuterAlt(_localctx, 1);
    setState(633);
    match(TestFlowDSLParser::LBRACKET);
    setState(645);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (((((_la - 42) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 42)) & ((1ULL << (TestFlowDSLParser::TRUE_KW - 42))
      | (1ULL << (TestFlowDSLParser::FALSE_KW - 42))
      | (1ULL << (TestFlowDSLParser::NULL_KW - 42))
      | (1ULL << (TestFlowDSLParser::LBRACE - 42))
      | (1ULL << (TestFlowDSLParser::LBRACKET - 42))
      | (1ULL << (TestFlowDSLParser::RESOURCE_PATH - 42))
      | (1ULL << (TestFlowDSLParser::PARAM_DURATION_LIT - 42))
      | (1ULL << (TestFlowDSLParser::PARAM_REF - 42))
      | (1ULL << (TestFlowDSLParser::DURATION_LIT - 42))
      | (1ULL << (TestFlowDSLParser::FLOAT - 42))
      | (1ULL << (TestFlowDSLParser::INTEGER - 42))
      | (1ULL << (TestFlowDSLParser::STRING - 42))
      | (1ULL << (TestFlowDSLParser::IDENT - 42)))) != 0)) {
      setState(634);
      jsonValue();
      setState(639);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 91, _ctx);
      while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
        if (alt == 1) {
          setState(635);
          match(TestFlowDSLParser::COMMA);
          setState(636);
          jsonValue(); 
        }
        setState(641);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 91, _ctx);
      }
      setState(643);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COMMA) {
        setState(642);
        match(TestFlowDSLParser::COMMA);
      }
    }
    setState(647);
    match(TestFlowDSLParser::RBRACKET);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- LiteralValueContext ------------------------------------------------------------------

TestFlowDSLParser::LiteralValueContext::LiteralValueContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::DURATION_LIT() {
  return getToken(TestFlowDSLParser::DURATION_LIT, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::PARAM_DURATION_LIT() {
  return getToken(TestFlowDSLParser::PARAM_DURATION_LIT, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::FLOAT() {
  return getToken(TestFlowDSLParser::FLOAT, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::INTEGER() {
  return getToken(TestFlowDSLParser::INTEGER, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::TRUE_KW() {
  return getToken(TestFlowDSLParser::TRUE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::FALSE_KW() {
  return getToken(TestFlowDSLParser::FALSE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::NULL_KW() {
  return getToken(TestFlowDSLParser::NULL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::PARAM_REF() {
  return getToken(TestFlowDSLParser::PARAM_REF, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}


size_t TestFlowDSLParser::LiteralValueContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleLiteralValue;
}


std::any TestFlowDSLParser::LiteralValueContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitLiteralValue(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::LiteralValueContext* TestFlowDSLParser::literalValue() {
  LiteralValueContext *_localctx = _tracker.createInstance<LiteralValueContext>(_ctx, getState());
  enterRule(_localctx, 84, TestFlowDSLParser::RuleLiteralValue);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(649);
    _la = _input->LA(1);
    if (!(((((_la - 42) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 42)) & ((1ULL << (TestFlowDSLParser::TRUE_KW - 42))
      | (1ULL << (TestFlowDSLParser::FALSE_KW - 42))
      | (1ULL << (TestFlowDSLParser::NULL_KW - 42))
      | (1ULL << (TestFlowDSLParser::PARAM_DURATION_LIT - 42))
      | (1ULL << (TestFlowDSLParser::PARAM_REF - 42))
      | (1ULL << (TestFlowDSLParser::DURATION_LIT - 42))
      | (1ULL << (TestFlowDSLParser::FLOAT - 42))
      | (1ULL << (TestFlowDSLParser::INTEGER - 42))
      | (1ULL << (TestFlowDSLParser::STRING - 42))
      | (1ULL << (TestFlowDSLParser::IDENT - 42)))) != 0))) {
    _errHandler->recoverInline(this);
    }
    else {
      _errHandler->reportMatch(this);
      consume();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

bool TestFlowDSLParser::sempred(RuleContext *context, size_t ruleIndex, size_t predicateIndex) {
  switch (ruleIndex) {
    case 29: return conditionExprSempred(antlrcpp::downCast<ConditionExprContext *>(context), predicateIndex);

  default:
    break;
  }
  return true;
}

bool TestFlowDSLParser::conditionExprSempred(ConditionExprContext *_localctx, size_t predicateIndex) {
  switch (predicateIndex) {
    case 0: return precpred(_ctx, 4);
    case 1: return precpred(_ctx, 3);

  default:
    break;
  }
  return true;
}

void TestFlowDSLParser::initialize() {
  std::call_once(testflowdslParserOnceFlag, testflowdslParserInitialize);
}
