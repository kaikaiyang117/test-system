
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
      "script", "caseHeader", "paramDecl", "stageBlock", "stageName", "stageElement", 
      "sampleDecl", "tableSubscribeClause", "tableSubscribeDecl", "rebindDecl", 
      "eventWatcherDecl", "stageItem", "timeWindowClause", "stepModifier", 
      "stepStmt", "legacyBranchStmt", "parallelBlock", "parallelItem", "ifBlock", 
      "elseClause", "actionBody", "callAction", "faultAction", "waitAction", 
      "waitUntilAction", "drmsAction", "assertAction", "assertTiming", "observeClause", 
      "conditionExpr", "atomicCondition", "compareOp", "nodeList", "bracketTarget", 
      "nodeRef", "stepId", "pathExpr", "durationVal", "scalarNumber", "textValue", 
      "jsonObject", "jsonPair", "jsonKey", "jsonValue", "jsonArray", "literalValue"
    },
    std::vector<std::string>{
      "", "'\\u7528\\u4F8B'", "'\\u53C2\\u6570'", "'\\u9636\\u6BB5'", "'\\u73AF\\u5883\\u51C6\\u5907'", 
      "'\\u6D4B\\u8BD5\\u6267\\u884C'", "'\\u73AF\\u5883\\u6E05\\u7406'", 
      "'\\u91C7\\u6837'", "'\\u5468\\u671F'", "'\\u6B65\\u9AA4'", "'\\u8C03\\u7528'", 
      "'\\u6CE8\\u5165\\u6545\\u969C'", "'\\u7B49\\u5F85\\u76F4\\u5230'", 
      "'\\u7B49\\u5F85'", "'\\u8D85\\u65F6'", "", "'DRMS\\u8BED\\u53E5'", 
      "'\\u65AD\\u8A00'", "'\\u9650\\u65F6'", "'\\u4FDD\\u6301'", "", "", 
      "", "'\\u5F53'", "'\\u5EF6\\u8FDF'", "", "'\\u5982\\u679C'", "'\\u5426\\u5219'", 
      "'\\u4E0A\\u9650'", "'\\u540C\\u6B65\\u504F\\u5DEE'", "'\\u8BA2\\u9605'", 
      "'\\u63D0\\u524D\\u91CF'", "'\\u8986\\u76D6'", "'\\u6536\\u675F\\u76F4\\u5230'", 
      "'\\u6D4B\\u8BD5\\u9879'", "'\\u53EF\\u9009'", "'\\u526F\\u4F5C\\u7528'", 
      "'\\u914D\\u5BF9'", "'\\u95E8\\u63A7'", "'\\u91CD\\u7ED1\\u5B9A'", 
      "'\\u5C31\\u7EEA\\u6838\\u9A8C'", "", "'\\u8BEF\\u5DEE<='", "'true'", 
      "'false'", "'null'", "'->'", "'&&'", "'||'", "'=='", "'!='", "'>='", 
      "'<='", "'='", "'>'", "'<'", "'{'", "'}'", "'['", "']'", "'('", "')'", 
      "','", "':'", "';'"
    },
    std::vector<std::string>{
      "", "CASE_KW", "PARAM_KW", "STAGE_KW", "STAGE_SETUP", "STAGE_EXEC", 
      "STAGE_CLEANUP", "SAMPLE_KW", "PERIOD_KW", "STEP_KW", "CALL_KW", "FAULT_KW", 
      "WAIT_UNTIL_KW", "WAIT_KW", "TIMEOUT_KW", "DRMS_RAW_STMT", "DRMS_KW", 
      "ASSERT_KW", "WITHIN_KW", "HOLD_KW", "OBSERVE_KW", "WINDOW_KW", "AFTER_KW", 
      "WHEN_KW", "DELAY_KW", "PARALLEL_KW", "IF_KW", "ELSE_KW", "BUDGET_KW", 
      "SYNC_TOL_KW", "SUBSCRIBE_KW", "LEAD_KW", "COVER_KW", "UNTIL_COND_KW", 
      "TEST_ITEM_KW", "OPTIONAL_KW", "SIDE_EFFECT_KW", "PAIR_KW", "GATE_KW", 
      "REBIND_KW", "READINESS_KW", "CONTAINS_KW", "ERR_LE_KW", "TRUE_KW", 
      "FALSE_KW", "NULL_KW", "ARROW", "AND", "OR", "EQEQ", "NEQ", "GTE", 
      "LTE", "EQ", "GT", "LT", "LBRACE", "RBRACE", "LBRACKET", "RBRACKET", 
      "LPAREN", "RPAREN", "COMMA", "COLON", "SEMI", "RESOURCE_PATH", "PARAM_DURATION_MS", 
      "PARAM_REF", "DURATION_MS", "FLOAT", "INTEGER", "STRING", "IDENT", 
      "WS", "HASH_COMMENT", "SLASH_COMMENT", "DASH_COMMENT", "BLOCK_COMMENT"
    }
  );
  static const int32_t serializedATNSegment[] = {
  	4,1,77,620,2,0,7,0,2,1,7,1,2,2,7,2,2,3,7,3,2,4,7,4,2,5,7,5,2,6,7,6,2,
  	7,7,7,2,8,7,8,2,9,7,9,2,10,7,10,2,11,7,11,2,12,7,12,2,13,7,13,2,14,7,
  	14,2,15,7,15,2,16,7,16,2,17,7,17,2,18,7,18,2,19,7,19,2,20,7,20,2,21,7,
  	21,2,22,7,22,2,23,7,23,2,24,7,24,2,25,7,25,2,26,7,26,2,27,7,27,2,28,7,
  	28,2,29,7,29,2,30,7,30,2,31,7,31,2,32,7,32,2,33,7,33,2,34,7,34,2,35,7,
  	35,2,36,7,36,2,37,7,37,2,38,7,38,2,39,7,39,2,40,7,40,2,41,7,41,2,42,7,
  	42,2,43,7,43,2,44,7,44,2,45,7,45,1,0,3,0,94,8,0,1,0,5,0,97,8,0,10,0,12,
  	0,100,9,0,1,0,5,0,103,8,0,10,0,12,0,106,9,0,1,0,1,0,1,1,1,1,1,1,3,1,113,
  	8,1,1,2,1,2,1,2,1,2,1,2,3,2,120,8,2,1,2,3,2,123,8,2,1,3,1,3,1,3,1,3,3,
  	3,129,8,3,1,3,1,3,5,3,133,8,3,10,3,12,3,136,9,3,1,3,1,3,1,3,1,3,1,3,1,
  	3,3,3,144,8,3,1,3,3,3,147,8,3,1,3,5,3,150,8,3,10,3,12,3,153,9,3,3,3,155,
  	8,3,1,4,1,4,1,5,1,5,1,5,1,5,1,5,3,5,164,8,5,1,6,1,6,1,6,1,6,1,6,1,6,1,
  	6,3,6,173,8,6,1,6,5,6,176,8,6,10,6,12,6,179,9,6,1,6,1,6,1,6,1,6,1,6,1,
  	6,1,6,3,6,188,8,6,1,6,4,6,191,8,6,11,6,12,6,192,3,6,195,8,6,1,7,1,7,1,
  	7,1,7,1,7,3,7,202,8,7,1,7,1,7,1,7,1,7,1,7,1,7,1,7,1,7,3,7,212,8,7,1,8,
  	1,8,1,8,1,8,1,8,5,8,219,8,8,10,8,12,8,222,9,8,1,8,3,8,225,8,8,1,9,1,9,
  	1,9,1,9,1,9,1,9,1,9,1,9,1,9,1,9,1,9,1,9,1,9,1,9,3,9,241,8,9,1,9,5,9,244,
  	8,9,10,9,12,9,247,9,9,3,9,249,8,9,1,9,3,9,252,8,9,1,9,3,9,255,8,9,1,10,
  	1,10,3,10,259,8,10,1,10,1,10,1,10,1,10,1,10,3,10,266,8,10,1,10,1,10,3,
  	10,270,8,10,1,10,1,10,3,10,274,8,10,1,10,1,10,5,10,278,8,10,10,10,12,
  	10,281,9,10,1,10,3,10,284,8,10,1,11,1,11,1,11,3,11,289,8,11,1,12,1,12,
  	1,12,1,12,1,12,1,12,1,12,1,12,3,12,299,8,12,1,13,1,13,1,13,1,13,1,13,
  	1,13,1,13,1,13,1,13,1,13,1,13,1,13,3,13,313,8,13,1,14,1,14,1,14,1,14,
  	1,14,5,14,320,8,14,10,14,12,14,323,9,14,1,14,1,14,5,14,327,8,14,10,14,
  	12,14,330,9,14,1,14,3,14,333,8,14,1,15,1,15,1,15,5,15,338,8,15,10,15,
  	12,15,341,9,15,1,15,1,15,5,15,345,8,15,10,15,12,15,348,9,15,1,15,3,15,
  	351,8,15,1,16,1,16,1,16,3,16,356,8,16,1,16,1,16,1,16,5,16,361,8,16,10,
  	16,12,16,364,9,16,1,16,1,16,5,16,368,8,16,10,16,12,16,371,9,16,1,16,1,
  	16,1,16,1,16,1,16,3,16,378,8,16,1,16,1,16,1,16,5,16,383,8,16,10,16,12,
  	16,386,9,16,1,16,3,16,389,8,16,1,16,4,16,392,8,16,11,16,12,16,393,3,16,
  	396,8,16,1,17,1,17,3,17,400,8,17,1,18,1,18,3,18,404,8,18,1,18,1,18,1,
  	18,1,18,1,18,5,18,411,8,18,10,18,12,18,414,9,18,1,18,1,18,3,18,418,8,
  	18,1,19,1,19,1,19,5,19,423,8,19,10,19,12,19,426,9,19,1,19,1,19,1,19,3,
  	19,431,8,19,1,20,1,20,1,20,1,20,1,20,1,20,3,20,439,8,20,1,21,1,21,1,21,
  	3,21,444,8,21,1,21,3,21,447,8,21,1,22,1,22,1,22,3,22,452,8,22,1,22,3,
  	22,455,8,22,1,23,1,23,1,23,3,23,460,8,23,1,24,1,24,1,24,1,24,1,24,1,24,
  	1,24,3,24,469,8,24,1,25,1,25,1,25,3,25,474,8,25,1,25,3,25,477,8,25,1,
  	26,1,26,1,26,3,26,482,8,26,1,26,3,26,485,8,26,1,26,3,26,488,8,26,1,27,
  	1,27,1,27,1,27,3,27,494,8,27,1,28,1,28,1,28,1,29,1,29,1,29,1,29,1,29,
  	1,29,3,29,505,8,29,1,29,1,29,1,29,1,29,1,29,1,29,5,29,513,8,29,10,29,
  	12,29,516,9,29,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,3,30,
  	528,8,30,1,31,1,31,1,32,1,32,1,32,1,32,5,32,536,8,32,10,32,12,32,539,
  	9,32,1,32,1,32,1,33,1,33,1,33,1,33,5,33,547,8,33,10,33,12,33,550,9,33,
  	1,33,1,33,1,34,1,34,1,35,1,35,1,36,1,36,1,37,1,37,1,38,1,38,1,39,1,39,
  	1,40,1,40,1,40,1,40,5,40,570,8,40,10,40,12,40,573,9,40,1,40,3,40,576,
  	8,40,3,40,578,8,40,1,40,1,40,1,41,1,41,1,41,1,41,1,42,1,42,1,43,1,43,
  	1,43,1,43,1,43,1,43,1,43,1,43,1,43,1,43,1,43,1,43,3,43,600,8,43,1,44,
  	1,44,1,44,1,44,5,44,606,8,44,10,44,12,44,609,9,44,1,44,3,44,612,8,44,
  	3,44,614,8,44,1,44,1,44,1,45,1,45,1,45,0,1,58,46,0,2,4,6,8,10,12,14,16,
  	18,20,22,24,26,28,30,32,34,36,38,40,42,44,46,48,50,52,54,56,58,60,62,
  	64,66,68,70,72,74,76,78,80,82,84,86,88,90,0,9,1,0,4,6,2,0,41,41,49,55,
  	2,0,67,67,71,72,2,0,70,70,72,72,3,0,65,65,67,67,71,71,2,0,66,68,70,70,
  	2,0,67,67,69,70,7,0,1,3,7,9,14,14,20,22,24,24,28,41,71,72,2,0,43,45,65,
  	72,684,0,93,1,0,0,0,2,109,1,0,0,0,4,114,1,0,0,0,6,154,1,0,0,0,8,156,1,
  	0,0,0,10,163,1,0,0,0,12,194,1,0,0,0,14,211,1,0,0,0,16,213,1,0,0,0,18,
  	226,1,0,0,0,20,256,1,0,0,0,22,288,1,0,0,0,24,290,1,0,0,0,26,312,1,0,0,
  	0,28,314,1,0,0,0,30,334,1,0,0,0,32,395,1,0,0,0,34,399,1,0,0,0,36,401,
  	1,0,0,0,38,430,1,0,0,0,40,438,1,0,0,0,42,440,1,0,0,0,44,448,1,0,0,0,46,
  	456,1,0,0,0,48,461,1,0,0,0,50,476,1,0,0,0,52,478,1,0,0,0,54,493,1,0,0,
  	0,56,495,1,0,0,0,58,504,1,0,0,0,60,527,1,0,0,0,62,529,1,0,0,0,64,531,
  	1,0,0,0,66,542,1,0,0,0,68,553,1,0,0,0,70,555,1,0,0,0,72,557,1,0,0,0,74,
  	559,1,0,0,0,76,561,1,0,0,0,78,563,1,0,0,0,80,565,1,0,0,0,82,581,1,0,0,
  	0,84,585,1,0,0,0,86,599,1,0,0,0,88,601,1,0,0,0,90,617,1,0,0,0,92,94,3,
  	2,1,0,93,92,1,0,0,0,93,94,1,0,0,0,94,98,1,0,0,0,95,97,3,4,2,0,96,95,1,
  	0,0,0,97,100,1,0,0,0,98,96,1,0,0,0,98,99,1,0,0,0,99,104,1,0,0,0,100,98,
  	1,0,0,0,101,103,3,6,3,0,102,101,1,0,0,0,103,106,1,0,0,0,104,102,1,0,0,
  	0,104,105,1,0,0,0,105,107,1,0,0,0,106,104,1,0,0,0,107,108,5,0,0,1,108,
  	1,1,0,0,0,109,110,5,1,0,0,110,112,3,78,39,0,111,113,5,64,0,0,112,111,
  	1,0,0,0,112,113,1,0,0,0,113,3,1,0,0,0,114,115,5,2,0,0,115,116,5,72,0,
  	0,116,119,5,53,0,0,117,120,3,90,45,0,118,120,3,88,44,0,119,117,1,0,0,
  	0,119,118,1,0,0,0,120,122,1,0,0,0,121,123,5,64,0,0,122,121,1,0,0,0,122,
  	123,1,0,0,0,123,5,1,0,0,0,124,125,5,3,0,0,125,128,3,8,4,0,126,127,5,28,
  	0,0,127,129,3,74,37,0,128,126,1,0,0,0,128,129,1,0,0,0,129,130,1,0,0,0,
  	130,134,5,56,0,0,131,133,3,10,5,0,132,131,1,0,0,0,133,136,1,0,0,0,134,
  	132,1,0,0,0,134,135,1,0,0,0,135,137,1,0,0,0,136,134,1,0,0,0,137,138,5,
  	57,0,0,138,155,1,0,0,0,139,140,5,3,0,0,140,143,3,8,4,0,141,142,5,28,0,
  	0,142,144,3,74,37,0,143,141,1,0,0,0,143,144,1,0,0,0,144,146,1,0,0,0,145,
  	147,5,63,0,0,146,145,1,0,0,0,146,147,1,0,0,0,147,151,1,0,0,0,148,150,
  	3,10,5,0,149,148,1,0,0,0,150,153,1,0,0,0,151,149,1,0,0,0,151,152,1,0,
  	0,0,152,155,1,0,0,0,153,151,1,0,0,0,154,124,1,0,0,0,154,139,1,0,0,0,155,
  	7,1,0,0,0,156,157,7,0,0,0,157,9,1,0,0,0,158,164,3,12,6,0,159,164,3,16,
  	8,0,160,164,3,18,9,0,161,164,3,20,10,0,162,164,3,22,11,0,163,158,1,0,
  	0,0,163,159,1,0,0,0,163,160,1,0,0,0,163,161,1,0,0,0,163,162,1,0,0,0,164,
  	11,1,0,0,0,165,166,5,7,0,0,166,167,3,64,32,0,167,168,5,8,0,0,168,169,
  	3,74,37,0,169,170,5,56,0,0,170,177,5,65,0,0,171,173,5,62,0,0,172,171,
  	1,0,0,0,172,173,1,0,0,0,173,174,1,0,0,0,174,176,5,65,0,0,175,172,1,0,
  	0,0,176,179,1,0,0,0,177,175,1,0,0,0,177,178,1,0,0,0,178,180,1,0,0,0,179,
  	177,1,0,0,0,180,181,5,57,0,0,181,195,1,0,0,0,182,183,5,7,0,0,183,184,
  	3,64,32,0,184,185,5,8,0,0,185,187,3,74,37,0,186,188,5,63,0,0,187,186,
  	1,0,0,0,187,188,1,0,0,0,188,190,1,0,0,0,189,191,5,65,0,0,190,189,1,0,
  	0,0,191,192,1,0,0,0,192,190,1,0,0,0,192,193,1,0,0,0,193,195,1,0,0,0,194,
  	165,1,0,0,0,194,182,1,0,0,0,195,13,1,0,0,0,196,212,3,24,12,0,197,198,
  	5,31,0,0,198,201,3,74,37,0,199,200,5,22,0,0,200,202,3,70,35,0,201,199,
  	1,0,0,0,201,202,1,0,0,0,202,212,1,0,0,0,203,204,5,32,0,0,204,212,3,74,
  	37,0,205,206,5,8,0,0,206,212,3,74,37,0,207,208,5,28,0,0,208,212,3,74,
  	37,0,209,210,5,33,0,0,210,212,3,58,29,0,211,196,1,0,0,0,211,197,1,0,0,
  	0,211,203,1,0,0,0,211,205,1,0,0,0,211,207,1,0,0,0,211,209,1,0,0,0,212,
  	15,1,0,0,0,213,214,5,30,0,0,214,215,3,70,35,0,215,216,3,64,32,0,216,220,
  	3,72,36,0,217,219,3,14,7,0,218,217,1,0,0,0,219,222,1,0,0,0,220,218,1,
  	0,0,0,220,221,1,0,0,0,221,224,1,0,0,0,222,220,1,0,0,0,223,225,5,64,0,
  	0,224,223,1,0,0,0,224,225,1,0,0,0,225,17,1,0,0,0,226,227,5,39,0,0,227,
  	228,3,70,35,0,228,229,5,23,0,0,229,230,5,60,0,0,230,231,3,58,29,0,231,
  	232,5,61,0,0,232,233,5,2,0,0,233,234,5,72,0,0,234,235,5,53,0,0,235,251,
  	3,72,36,0,236,237,5,40,0,0,237,248,5,56,0,0,238,245,3,58,29,0,239,241,
  	5,62,0,0,240,239,1,0,0,0,240,241,1,0,0,0,241,242,1,0,0,0,242,244,3,58,
  	29,0,243,240,1,0,0,0,244,247,1,0,0,0,245,243,1,0,0,0,245,246,1,0,0,0,
  	246,249,1,0,0,0,247,245,1,0,0,0,248,238,1,0,0,0,248,249,1,0,0,0,249,250,
  	1,0,0,0,250,252,5,57,0,0,251,236,1,0,0,0,251,252,1,0,0,0,252,254,1,0,
  	0,0,253,255,5,64,0,0,254,253,1,0,0,0,254,255,1,0,0,0,255,19,1,0,0,0,256,
  	258,5,23,0,0,257,259,3,70,35,0,258,257,1,0,0,0,258,259,1,0,0,0,259,260,
  	1,0,0,0,260,261,5,60,0,0,261,262,3,58,29,0,262,265,5,61,0,0,263,264,5,
  	24,0,0,264,266,3,74,37,0,265,263,1,0,0,0,265,266,1,0,0,0,266,283,1,0,
  	0,0,267,269,5,46,0,0,268,270,3,66,33,0,269,268,1,0,0,0,269,270,1,0,0,
  	0,270,271,1,0,0,0,271,273,3,40,20,0,272,274,5,64,0,0,273,272,1,0,0,0,
  	273,274,1,0,0,0,274,284,1,0,0,0,275,279,5,56,0,0,276,278,3,22,11,0,277,
  	276,1,0,0,0,278,281,1,0,0,0,279,277,1,0,0,0,279,280,1,0,0,0,280,282,1,
  	0,0,0,281,279,1,0,0,0,282,284,5,57,0,0,283,267,1,0,0,0,283,275,1,0,0,
  	0,284,21,1,0,0,0,285,289,3,28,14,0,286,289,3,32,16,0,287,289,3,36,18,
  	0,288,285,1,0,0,0,288,286,1,0,0,0,288,287,1,0,0,0,289,23,1,0,0,0,290,
  	291,5,21,0,0,291,292,5,58,0,0,292,293,3,74,37,0,293,294,5,62,0,0,294,
  	295,3,74,37,0,295,298,5,59,0,0,296,297,5,22,0,0,297,299,3,70,35,0,298,
  	296,1,0,0,0,298,299,1,0,0,0,299,25,1,0,0,0,300,301,5,34,0,0,301,313,3,
  	78,39,0,302,313,5,35,0,0,303,304,5,36,0,0,304,313,3,78,39,0,305,306,5,
  	37,0,0,306,313,3,78,39,0,307,308,5,38,0,0,308,309,5,60,0,0,309,310,3,
  	58,29,0,310,311,5,61,0,0,311,313,1,0,0,0,312,300,1,0,0,0,312,302,1,0,
  	0,0,312,303,1,0,0,0,312,305,1,0,0,0,312,307,1,0,0,0,313,27,1,0,0,0,314,
  	315,5,9,0,0,315,316,3,70,35,0,316,321,3,66,33,0,317,320,3,24,12,0,318,
  	320,3,26,13,0,319,317,1,0,0,0,319,318,1,0,0,0,320,323,1,0,0,0,321,319,
  	1,0,0,0,321,322,1,0,0,0,322,324,1,0,0,0,323,321,1,0,0,0,324,328,3,40,
  	20,0,325,327,3,26,13,0,326,325,1,0,0,0,327,330,1,0,0,0,328,326,1,0,0,
  	0,328,329,1,0,0,0,329,332,1,0,0,0,330,328,1,0,0,0,331,333,5,64,0,0,332,
  	331,1,0,0,0,332,333,1,0,0,0,333,29,1,0,0,0,334,339,3,66,33,0,335,338,
  	3,24,12,0,336,338,3,26,13,0,337,335,1,0,0,0,337,336,1,0,0,0,338,341,1,
  	0,0,0,339,337,1,0,0,0,339,340,1,0,0,0,340,342,1,0,0,0,341,339,1,0,0,0,
  	342,346,3,40,20,0,343,345,3,26,13,0,344,343,1,0,0,0,345,348,1,0,0,0,346,
  	344,1,0,0,0,346,347,1,0,0,0,347,350,1,0,0,0,348,346,1,0,0,0,349,351,5,
  	64,0,0,350,349,1,0,0,0,350,351,1,0,0,0,351,31,1,0,0,0,352,353,5,25,0,
  	0,353,355,3,70,35,0,354,356,5,71,0,0,355,354,1,0,0,0,355,356,1,0,0,0,
  	356,362,1,0,0,0,357,358,5,29,0,0,358,361,3,74,37,0,359,361,3,26,13,0,
  	360,357,1,0,0,0,360,359,1,0,0,0,361,364,1,0,0,0,362,360,1,0,0,0,362,363,
  	1,0,0,0,363,365,1,0,0,0,364,362,1,0,0,0,365,369,5,56,0,0,366,368,3,34,
  	17,0,367,366,1,0,0,0,368,371,1,0,0,0,369,367,1,0,0,0,369,370,1,0,0,0,
  	370,372,1,0,0,0,371,369,1,0,0,0,372,373,5,57,0,0,373,396,1,0,0,0,374,
  	375,5,25,0,0,375,377,3,70,35,0,376,378,5,71,0,0,377,376,1,0,0,0,377,378,
  	1,0,0,0,378,384,1,0,0,0,379,380,5,29,0,0,380,383,3,74,37,0,381,383,3,
  	26,13,0,382,379,1,0,0,0,382,381,1,0,0,0,383,386,1,0,0,0,384,382,1,0,0,
  	0,384,385,1,0,0,0,385,388,1,0,0,0,386,384,1,0,0,0,387,389,5,63,0,0,388,
  	387,1,0,0,0,388,389,1,0,0,0,389,391,1,0,0,0,390,392,3,30,15,0,391,390,
  	1,0,0,0,392,393,1,0,0,0,393,391,1,0,0,0,393,394,1,0,0,0,394,396,1,0,0,
  	0,395,352,1,0,0,0,395,374,1,0,0,0,396,33,1,0,0,0,397,400,3,28,14,0,398,
  	400,3,30,15,0,399,397,1,0,0,0,399,398,1,0,0,0,400,35,1,0,0,0,401,403,
  	5,26,0,0,402,404,3,70,35,0,403,402,1,0,0,0,403,404,1,0,0,0,404,405,1,
  	0,0,0,405,406,5,60,0,0,406,407,3,58,29,0,407,408,5,61,0,0,408,412,5,56,
  	0,0,409,411,3,22,11,0,410,409,1,0,0,0,411,414,1,0,0,0,412,410,1,0,0,0,
  	412,413,1,0,0,0,413,415,1,0,0,0,414,412,1,0,0,0,415,417,5,57,0,0,416,
  	418,3,38,19,0,417,416,1,0,0,0,417,418,1,0,0,0,418,37,1,0,0,0,419,420,
  	5,27,0,0,420,424,5,56,0,0,421,423,3,22,11,0,422,421,1,0,0,0,423,426,1,
  	0,0,0,424,422,1,0,0,0,424,425,1,0,0,0,425,427,1,0,0,0,426,424,1,0,0,0,
  	427,431,5,57,0,0,428,429,5,27,0,0,429,431,3,36,18,0,430,419,1,0,0,0,430,
  	428,1,0,0,0,431,39,1,0,0,0,432,439,3,42,21,0,433,439,3,44,22,0,434,439,
  	3,46,23,0,435,439,3,48,24,0,436,439,3,50,25,0,437,439,3,52,26,0,438,432,
  	1,0,0,0,438,433,1,0,0,0,438,434,1,0,0,0,438,435,1,0,0,0,438,436,1,0,0,
  	0,438,437,1,0,0,0,439,41,1,0,0,0,440,441,5,10,0,0,441,443,3,72,36,0,442,
  	444,3,80,40,0,443,442,1,0,0,0,443,444,1,0,0,0,444,446,1,0,0,0,445,447,
  	5,71,0,0,446,445,1,0,0,0,446,447,1,0,0,0,447,43,1,0,0,0,448,449,5,11,
  	0,0,449,451,3,72,36,0,450,452,3,80,40,0,451,450,1,0,0,0,451,452,1,0,0,
  	0,452,454,1,0,0,0,453,455,5,71,0,0,454,453,1,0,0,0,454,455,1,0,0,0,455,
  	45,1,0,0,0,456,457,5,13,0,0,457,459,3,74,37,0,458,460,5,71,0,0,459,458,
  	1,0,0,0,459,460,1,0,0,0,460,47,1,0,0,0,461,462,5,12,0,0,462,463,3,72,
  	36,0,463,464,3,62,31,0,464,465,3,90,45,0,465,466,5,14,0,0,466,468,3,74,
  	37,0,467,469,5,71,0,0,468,467,1,0,0,0,468,469,1,0,0,0,469,49,1,0,0,0,
  	470,477,5,15,0,0,471,473,5,16,0,0,472,474,5,63,0,0,473,472,1,0,0,0,473,
  	474,1,0,0,0,474,475,1,0,0,0,475,477,5,71,0,0,476,470,1,0,0,0,476,471,
  	1,0,0,0,477,51,1,0,0,0,478,479,5,17,0,0,479,481,3,58,29,0,480,482,3,54,
  	27,0,481,480,1,0,0,0,481,482,1,0,0,0,482,484,1,0,0,0,483,485,3,56,28,
  	0,484,483,1,0,0,0,484,485,1,0,0,0,485,487,1,0,0,0,486,488,5,71,0,0,487,
  	486,1,0,0,0,487,488,1,0,0,0,488,53,1,0,0,0,489,490,5,18,0,0,490,494,3,
  	74,37,0,491,492,5,19,0,0,492,494,3,74,37,0,493,489,1,0,0,0,493,491,1,
  	0,0,0,494,55,1,0,0,0,495,496,5,20,0,0,496,497,3,74,37,0,497,57,1,0,0,
  	0,498,499,6,29,-1,0,499,500,5,60,0,0,500,501,3,58,29,0,501,502,5,61,0,
  	0,502,505,1,0,0,0,503,505,3,60,30,0,504,498,1,0,0,0,504,503,1,0,0,0,505,
  	514,1,0,0,0,506,507,10,4,0,0,507,508,5,47,0,0,508,513,3,58,29,5,509,510,
  	10,3,0,0,510,511,5,48,0,0,511,513,3,58,29,4,512,506,1,0,0,0,512,509,1,
  	0,0,0,513,516,1,0,0,0,514,512,1,0,0,0,514,515,1,0,0,0,515,59,1,0,0,0,
  	516,514,1,0,0,0,517,518,3,72,36,0,518,519,5,42,0,0,519,520,3,72,36,0,
  	520,521,5,63,0,0,521,522,3,76,38,0,522,528,1,0,0,0,523,524,3,72,36,0,
  	524,525,3,62,31,0,525,526,3,90,45,0,526,528,1,0,0,0,527,517,1,0,0,0,527,
  	523,1,0,0,0,528,61,1,0,0,0,529,530,7,1,0,0,530,63,1,0,0,0,531,532,5,58,
  	0,0,532,537,3,68,34,0,533,534,5,62,0,0,534,536,3,68,34,0,535,533,1,0,
  	0,0,536,539,1,0,0,0,537,535,1,0,0,0,537,538,1,0,0,0,538,540,1,0,0,0,539,
  	537,1,0,0,0,540,541,5,59,0,0,541,65,1,0,0,0,542,543,5,58,0,0,543,548,
  	3,68,34,0,544,545,5,62,0,0,545,547,3,68,34,0,546,544,1,0,0,0,547,550,
  	1,0,0,0,548,546,1,0,0,0,548,549,1,0,0,0,549,551,1,0,0,0,550,548,1,0,0,
  	0,551,552,5,59,0,0,552,67,1,0,0,0,553,554,7,2,0,0,554,69,1,0,0,0,555,
  	556,7,3,0,0,556,71,1,0,0,0,557,558,7,4,0,0,558,73,1,0,0,0,559,560,7,5,
  	0,0,560,75,1,0,0,0,561,562,7,6,0,0,562,77,1,0,0,0,563,564,7,2,0,0,564,
  	79,1,0,0,0,565,577,5,56,0,0,566,571,3,82,41,0,567,568,5,62,0,0,568,570,
  	3,82,41,0,569,567,1,0,0,0,570,573,1,0,0,0,571,569,1,0,0,0,571,572,1,0,
  	0,0,572,575,1,0,0,0,573,571,1,0,0,0,574,576,5,62,0,0,575,574,1,0,0,0,
  	575,576,1,0,0,0,576,578,1,0,0,0,577,566,1,0,0,0,577,578,1,0,0,0,578,579,
  	1,0,0,0,579,580,5,57,0,0,580,81,1,0,0,0,581,582,3,84,42,0,582,583,5,63,
  	0,0,583,584,3,86,43,0,584,83,1,0,0,0,585,586,7,7,0,0,586,85,1,0,0,0,587,
  	600,5,71,0,0,588,600,5,69,0,0,589,600,5,70,0,0,590,600,5,43,0,0,591,600,
  	5,44,0,0,592,600,5,45,0,0,593,600,5,67,0,0,594,600,5,68,0,0,595,600,5,
  	66,0,0,596,600,5,65,0,0,597,600,3,80,40,0,598,600,3,88,44,0,599,587,1,
  	0,0,0,599,588,1,0,0,0,599,589,1,0,0,0,599,590,1,0,0,0,599,591,1,0,0,0,
  	599,592,1,0,0,0,599,593,1,0,0,0,599,594,1,0,0,0,599,595,1,0,0,0,599,596,
  	1,0,0,0,599,597,1,0,0,0,599,598,1,0,0,0,600,87,1,0,0,0,601,613,5,58,0,
  	0,602,607,3,86,43,0,603,604,5,62,0,0,604,606,3,86,43,0,605,603,1,0,0,
  	0,606,609,1,0,0,0,607,605,1,0,0,0,607,608,1,0,0,0,608,611,1,0,0,0,609,
  	607,1,0,0,0,610,612,5,62,0,0,611,610,1,0,0,0,611,612,1,0,0,0,612,614,
  	1,0,0,0,613,602,1,0,0,0,613,614,1,0,0,0,614,615,1,0,0,0,615,616,5,59,
  	0,0,616,89,1,0,0,0,617,618,7,8,0,0,618,91,1,0,0,0,86,93,98,104,112,119,
  	122,128,134,143,146,151,154,163,172,177,187,192,194,201,211,220,224,240,
  	245,248,251,254,258,265,269,273,279,283,288,298,312,319,321,328,332,337,
  	339,346,350,355,360,362,369,377,382,384,388,393,395,399,403,412,417,424,
  	430,438,443,446,451,454,459,468,473,476,481,484,487,493,504,512,514,527,
  	537,548,571,575,577,599,607,611,613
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

std::vector<TestFlowDSLParser::ParamDeclContext *> TestFlowDSLParser::ScriptContext::paramDecl() {
  return getRuleContexts<TestFlowDSLParser::ParamDeclContext>();
}

TestFlowDSLParser::ParamDeclContext* TestFlowDSLParser::ScriptContext::paramDecl(size_t i) {
  return getRuleContext<TestFlowDSLParser::ParamDeclContext>(i);
}

std::vector<TestFlowDSLParser::StageBlockContext *> TestFlowDSLParser::ScriptContext::stageBlock() {
  return getRuleContexts<TestFlowDSLParser::StageBlockContext>();
}

TestFlowDSLParser::StageBlockContext* TestFlowDSLParser::ScriptContext::stageBlock(size_t i) {
  return getRuleContext<TestFlowDSLParser::StageBlockContext>(i);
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
    setState(93);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::CASE_KW) {
      setState(92);
      caseHeader();
    }
    setState(98);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == TestFlowDSLParser::PARAM_KW) {
      setState(95);
      paramDecl();
      setState(100);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(104);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == TestFlowDSLParser::STAGE_KW) {
      setState(101);
      stageBlock();
      setState(106);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(107);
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

TestFlowDSLParser::TextValueContext* TestFlowDSLParser::CaseHeaderContext::textValue() {
  return getRuleContext<TestFlowDSLParser::TextValueContext>(0);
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
    setState(109);
    match(TestFlowDSLParser::CASE_KW);
    setState(110);
    textValue();
    setState(112);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(111);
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
  enterRule(_localctx, 4, TestFlowDSLParser::RuleParamDecl);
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
    setState(114);
    match(TestFlowDSLParser::PARAM_KW);
    setState(115);
    match(TestFlowDSLParser::IDENT);
    setState(116);
    match(TestFlowDSLParser::EQ);
    setState(119);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::TRUE_KW:
      case TestFlowDSLParser::FALSE_KW:
      case TestFlowDSLParser::NULL_KW:
      case TestFlowDSLParser::RESOURCE_PATH:
      case TestFlowDSLParser::PARAM_DURATION_MS:
      case TestFlowDSLParser::PARAM_REF:
      case TestFlowDSLParser::DURATION_MS:
      case TestFlowDSLParser::FLOAT:
      case TestFlowDSLParser::INTEGER:
      case TestFlowDSLParser::STRING:
      case TestFlowDSLParser::IDENT: {
        setState(117);
        literalValue();
        break;
      }

      case TestFlowDSLParser::LBRACKET: {
        setState(118);
        jsonArray();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    setState(122);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(121);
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

//----------------- StageBlockContext ------------------------------------------------------------------

TestFlowDSLParser::StageBlockContext::StageBlockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::StageBlockContext::STAGE_KW() {
  return getToken(TestFlowDSLParser::STAGE_KW, 0);
}

TestFlowDSLParser::StageNameContext* TestFlowDSLParser::StageBlockContext::stageName() {
  return getRuleContext<TestFlowDSLParser::StageNameContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::StageBlockContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::StageBlockContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::StageBlockContext::BUDGET_KW() {
  return getToken(TestFlowDSLParser::BUDGET_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::StageBlockContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

std::vector<TestFlowDSLParser::StageElementContext *> TestFlowDSLParser::StageBlockContext::stageElement() {
  return getRuleContexts<TestFlowDSLParser::StageElementContext>();
}

TestFlowDSLParser::StageElementContext* TestFlowDSLParser::StageBlockContext::stageElement(size_t i) {
  return getRuleContext<TestFlowDSLParser::StageElementContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::StageBlockContext::COLON() {
  return getToken(TestFlowDSLParser::COLON, 0);
}


size_t TestFlowDSLParser::StageBlockContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleStageBlock;
}


std::any TestFlowDSLParser::StageBlockContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitStageBlock(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::StageBlockContext* TestFlowDSLParser::stageBlock() {
  StageBlockContext *_localctx = _tracker.createInstance<StageBlockContext>(_ctx, getState());
  enterRule(_localctx, 6, TestFlowDSLParser::RuleStageBlock);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(154);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 11, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(124);
      match(TestFlowDSLParser::STAGE_KW);
      setState(125);
      stageName();
      setState(128);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::BUDGET_KW) {
        setState(126);
        match(TestFlowDSLParser::BUDGET_KW);
        setState(127);
        durationVal();
      }
      setState(130);
      match(TestFlowDSLParser::LBRACE);
      setState(134);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::SAMPLE_KW)
        | (1ULL << TestFlowDSLParser::STEP_KW)
        | (1ULL << TestFlowDSLParser::WHEN_KW)
        | (1ULL << TestFlowDSLParser::PARALLEL_KW)
        | (1ULL << TestFlowDSLParser::IF_KW)
        | (1ULL << TestFlowDSLParser::SUBSCRIBE_KW)
        | (1ULL << TestFlowDSLParser::REBIND_KW))) != 0)) {
        setState(131);
        stageElement();
        setState(136);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(137);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(139);
      match(TestFlowDSLParser::STAGE_KW);
      setState(140);
      stageName();
      setState(143);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::BUDGET_KW) {
        setState(141);
        match(TestFlowDSLParser::BUDGET_KW);
        setState(142);
        durationVal();
      }
      setState(146);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COLON) {
        setState(145);
        match(TestFlowDSLParser::COLON);
      }
      setState(151);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::SAMPLE_KW)
        | (1ULL << TestFlowDSLParser::STEP_KW)
        | (1ULL << TestFlowDSLParser::WHEN_KW)
        | (1ULL << TestFlowDSLParser::PARALLEL_KW)
        | (1ULL << TestFlowDSLParser::IF_KW)
        | (1ULL << TestFlowDSLParser::SUBSCRIBE_KW)
        | (1ULL << TestFlowDSLParser::REBIND_KW))) != 0)) {
        setState(148);
        stageElement();
        setState(153);
        _errHandler->sync(this);
        _la = _input->LA(1);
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

//----------------- StageNameContext ------------------------------------------------------------------

TestFlowDSLParser::StageNameContext::StageNameContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::StageNameContext::STAGE_SETUP() {
  return getToken(TestFlowDSLParser::STAGE_SETUP, 0);
}

tree::TerminalNode* TestFlowDSLParser::StageNameContext::STAGE_EXEC() {
  return getToken(TestFlowDSLParser::STAGE_EXEC, 0);
}

tree::TerminalNode* TestFlowDSLParser::StageNameContext::STAGE_CLEANUP() {
  return getToken(TestFlowDSLParser::STAGE_CLEANUP, 0);
}


size_t TestFlowDSLParser::StageNameContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleStageName;
}


std::any TestFlowDSLParser::StageNameContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitStageName(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::StageNameContext* TestFlowDSLParser::stageName() {
  StageNameContext *_localctx = _tracker.createInstance<StageNameContext>(_ctx, getState());
  enterRule(_localctx, 8, TestFlowDSLParser::RuleStageName);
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
    setState(156);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::STAGE_SETUP)
      | (1ULL << TestFlowDSLParser::STAGE_EXEC)
      | (1ULL << TestFlowDSLParser::STAGE_CLEANUP))) != 0))) {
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

//----------------- StageElementContext ------------------------------------------------------------------

TestFlowDSLParser::StageElementContext::StageElementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::SampleDeclContext* TestFlowDSLParser::StageElementContext::sampleDecl() {
  return getRuleContext<TestFlowDSLParser::SampleDeclContext>(0);
}

TestFlowDSLParser::TableSubscribeDeclContext* TestFlowDSLParser::StageElementContext::tableSubscribeDecl() {
  return getRuleContext<TestFlowDSLParser::TableSubscribeDeclContext>(0);
}

TestFlowDSLParser::RebindDeclContext* TestFlowDSLParser::StageElementContext::rebindDecl() {
  return getRuleContext<TestFlowDSLParser::RebindDeclContext>(0);
}

TestFlowDSLParser::EventWatcherDeclContext* TestFlowDSLParser::StageElementContext::eventWatcherDecl() {
  return getRuleContext<TestFlowDSLParser::EventWatcherDeclContext>(0);
}

TestFlowDSLParser::StageItemContext* TestFlowDSLParser::StageElementContext::stageItem() {
  return getRuleContext<TestFlowDSLParser::StageItemContext>(0);
}


size_t TestFlowDSLParser::StageElementContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleStageElement;
}


std::any TestFlowDSLParser::StageElementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitStageElement(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::StageElementContext* TestFlowDSLParser::stageElement() {
  StageElementContext *_localctx = _tracker.createInstance<StageElementContext>(_ctx, getState());
  enterRule(_localctx, 10, TestFlowDSLParser::RuleStageElement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(163);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::SAMPLE_KW: {
        enterOuterAlt(_localctx, 1);
        setState(158);
        sampleDecl();
        break;
      }

      case TestFlowDSLParser::SUBSCRIBE_KW: {
        enterOuterAlt(_localctx, 2);
        setState(159);
        tableSubscribeDecl();
        break;
      }

      case TestFlowDSLParser::REBIND_KW: {
        enterOuterAlt(_localctx, 3);
        setState(160);
        rebindDecl();
        break;
      }

      case TestFlowDSLParser::WHEN_KW: {
        enterOuterAlt(_localctx, 4);
        setState(161);
        eventWatcherDecl();
        break;
      }

      case TestFlowDSLParser::STEP_KW:
      case TestFlowDSLParser::PARALLEL_KW:
      case TestFlowDSLParser::IF_KW: {
        enterOuterAlt(_localctx, 5);
        setState(162);
        stageItem();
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

//----------------- SampleDeclContext ------------------------------------------------------------------

TestFlowDSLParser::SampleDeclContext::SampleDeclContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::SampleDeclContext::SAMPLE_KW() {
  return getToken(TestFlowDSLParser::SAMPLE_KW, 0);
}

TestFlowDSLParser::NodeListContext* TestFlowDSLParser::SampleDeclContext::nodeList() {
  return getRuleContext<TestFlowDSLParser::NodeListContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::SampleDeclContext::PERIOD_KW() {
  return getToken(TestFlowDSLParser::PERIOD_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::SampleDeclContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::SampleDeclContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::SampleDeclContext::RESOURCE_PATH() {
  return getTokens(TestFlowDSLParser::RESOURCE_PATH);
}

tree::TerminalNode* TestFlowDSLParser::SampleDeclContext::RESOURCE_PATH(size_t i) {
  return getToken(TestFlowDSLParser::RESOURCE_PATH, i);
}

tree::TerminalNode* TestFlowDSLParser::SampleDeclContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::SampleDeclContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::SampleDeclContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}

tree::TerminalNode* TestFlowDSLParser::SampleDeclContext::COLON() {
  return getToken(TestFlowDSLParser::COLON, 0);
}


size_t TestFlowDSLParser::SampleDeclContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleSampleDecl;
}


std::any TestFlowDSLParser::SampleDeclContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitSampleDecl(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::SampleDeclContext* TestFlowDSLParser::sampleDecl() {
  SampleDeclContext *_localctx = _tracker.createInstance<SampleDeclContext>(_ctx, getState());
  enterRule(_localctx, 12, TestFlowDSLParser::RuleSampleDecl);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(194);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 17, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(165);
      match(TestFlowDSLParser::SAMPLE_KW);
      setState(166);
      nodeList();
      setState(167);
      match(TestFlowDSLParser::PERIOD_KW);
      setState(168);
      durationVal();
      setState(169);
      match(TestFlowDSLParser::LBRACE);
      setState(170);
      match(TestFlowDSLParser::RESOURCE_PATH);
      setState(177);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == TestFlowDSLParser::COMMA

      || _la == TestFlowDSLParser::RESOURCE_PATH) {
        setState(172);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(171);
          match(TestFlowDSLParser::COMMA);
        }
        setState(174);
        match(TestFlowDSLParser::RESOURCE_PATH);
        setState(179);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(180);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(182);
      match(TestFlowDSLParser::SAMPLE_KW);
      setState(183);
      nodeList();
      setState(184);
      match(TestFlowDSLParser::PERIOD_KW);
      setState(185);
      durationVal();
      setState(187);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COLON) {
        setState(186);
        match(TestFlowDSLParser::COLON);
      }
      setState(190); 
      _errHandler->sync(this);
      _la = _input->LA(1);
      do {
        setState(189);
        match(TestFlowDSLParser::RESOURCE_PATH);
        setState(192); 
        _errHandler->sync(this);
        _la = _input->LA(1);
      } while (_la == TestFlowDSLParser::RESOURCE_PATH);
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

//----------------- TableSubscribeClauseContext ------------------------------------------------------------------

TestFlowDSLParser::TableSubscribeClauseContext::TableSubscribeClauseContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::TimeWindowClauseContext* TestFlowDSLParser::TableSubscribeClauseContext::timeWindowClause() {
  return getRuleContext<TestFlowDSLParser::TimeWindowClauseContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::TableSubscribeClauseContext::LEAD_KW() {
  return getToken(TestFlowDSLParser::LEAD_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::TableSubscribeClauseContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::TableSubscribeClauseContext::AFTER_KW() {
  return getToken(TestFlowDSLParser::AFTER_KW, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::TableSubscribeClauseContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::TableSubscribeClauseContext::COVER_KW() {
  return getToken(TestFlowDSLParser::COVER_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::TableSubscribeClauseContext::PERIOD_KW() {
  return getToken(TestFlowDSLParser::PERIOD_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::TableSubscribeClauseContext::BUDGET_KW() {
  return getToken(TestFlowDSLParser::BUDGET_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::TableSubscribeClauseContext::UNTIL_COND_KW() {
  return getToken(TestFlowDSLParser::UNTIL_COND_KW, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::TableSubscribeClauseContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}


size_t TestFlowDSLParser::TableSubscribeClauseContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleTableSubscribeClause;
}


std::any TestFlowDSLParser::TableSubscribeClauseContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitTableSubscribeClause(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::TableSubscribeClauseContext* TestFlowDSLParser::tableSubscribeClause() {
  TableSubscribeClauseContext *_localctx = _tracker.createInstance<TableSubscribeClauseContext>(_ctx, getState());
  enterRule(_localctx, 14, TestFlowDSLParser::RuleTableSubscribeClause);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(211);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::WINDOW_KW: {
        enterOuterAlt(_localctx, 1);
        setState(196);
        timeWindowClause();
        break;
      }

      case TestFlowDSLParser::LEAD_KW: {
        enterOuterAlt(_localctx, 2);
        setState(197);
        match(TestFlowDSLParser::LEAD_KW);
        setState(198);
        durationVal();
        setState(201);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::AFTER_KW) {
          setState(199);
          match(TestFlowDSLParser::AFTER_KW);
          setState(200);
          stepId();
        }
        break;
      }

      case TestFlowDSLParser::COVER_KW: {
        enterOuterAlt(_localctx, 3);
        setState(203);
        match(TestFlowDSLParser::COVER_KW);
        setState(204);
        durationVal();
        break;
      }

      case TestFlowDSLParser::PERIOD_KW: {
        enterOuterAlt(_localctx, 4);
        setState(205);
        match(TestFlowDSLParser::PERIOD_KW);
        setState(206);
        durationVal();
        break;
      }

      case TestFlowDSLParser::BUDGET_KW: {
        enterOuterAlt(_localctx, 5);
        setState(207);
        match(TestFlowDSLParser::BUDGET_KW);
        setState(208);
        durationVal();
        break;
      }

      case TestFlowDSLParser::UNTIL_COND_KW: {
        enterOuterAlt(_localctx, 6);
        setState(209);
        match(TestFlowDSLParser::UNTIL_COND_KW);
        setState(210);
        conditionExpr(0);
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

//----------------- TableSubscribeDeclContext ------------------------------------------------------------------

TestFlowDSLParser::TableSubscribeDeclContext::TableSubscribeDeclContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::TableSubscribeDeclContext::SUBSCRIBE_KW() {
  return getToken(TestFlowDSLParser::SUBSCRIBE_KW, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::TableSubscribeDeclContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

TestFlowDSLParser::NodeListContext* TestFlowDSLParser::TableSubscribeDeclContext::nodeList() {
  return getRuleContext<TestFlowDSLParser::NodeListContext>(0);
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::TableSubscribeDeclContext::pathExpr() {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(0);
}

std::vector<TestFlowDSLParser::TableSubscribeClauseContext *> TestFlowDSLParser::TableSubscribeDeclContext::tableSubscribeClause() {
  return getRuleContexts<TestFlowDSLParser::TableSubscribeClauseContext>();
}

TestFlowDSLParser::TableSubscribeClauseContext* TestFlowDSLParser::TableSubscribeDeclContext::tableSubscribeClause(size_t i) {
  return getRuleContext<TestFlowDSLParser::TableSubscribeClauseContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::TableSubscribeDeclContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}


size_t TestFlowDSLParser::TableSubscribeDeclContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleTableSubscribeDecl;
}


std::any TestFlowDSLParser::TableSubscribeDeclContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitTableSubscribeDecl(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::TableSubscribeDeclContext* TestFlowDSLParser::tableSubscribeDecl() {
  TableSubscribeDeclContext *_localctx = _tracker.createInstance<TableSubscribeDeclContext>(_ctx, getState());
  enterRule(_localctx, 16, TestFlowDSLParser::RuleTableSubscribeDecl);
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
    setState(213);
    match(TestFlowDSLParser::SUBSCRIBE_KW);
    setState(214);
    stepId();
    setState(215);
    nodeList();
    setState(216);
    pathExpr();
    setState(220);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::PERIOD_KW)
      | (1ULL << TestFlowDSLParser::WINDOW_KW)
      | (1ULL << TestFlowDSLParser::BUDGET_KW)
      | (1ULL << TestFlowDSLParser::LEAD_KW)
      | (1ULL << TestFlowDSLParser::COVER_KW)
      | (1ULL << TestFlowDSLParser::UNTIL_COND_KW))) != 0)) {
      setState(217);
      tableSubscribeClause();
      setState(222);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(224);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(223);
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

//----------------- RebindDeclContext ------------------------------------------------------------------

TestFlowDSLParser::RebindDeclContext::RebindDeclContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::REBIND_KW() {
  return getToken(TestFlowDSLParser::REBIND_KW, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::RebindDeclContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::WHEN_KW() {
  return getToken(TestFlowDSLParser::WHEN_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

std::vector<TestFlowDSLParser::ConditionExprContext *> TestFlowDSLParser::RebindDeclContext::conditionExpr() {
  return getRuleContexts<TestFlowDSLParser::ConditionExprContext>();
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::RebindDeclContext::conditionExpr(size_t i) {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::PARAM_KW() {
  return getToken(TestFlowDSLParser::PARAM_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::EQ() {
  return getToken(TestFlowDSLParser::EQ, 0);
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::RebindDeclContext::pathExpr() {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::READINESS_KW() {
  return getToken(TestFlowDSLParser::READINESS_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::RebindDeclContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::RebindDeclContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::RebindDeclContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleRebindDecl;
}


std::any TestFlowDSLParser::RebindDeclContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitRebindDecl(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::RebindDeclContext* TestFlowDSLParser::rebindDecl() {
  RebindDeclContext *_localctx = _tracker.createInstance<RebindDeclContext>(_ctx, getState());
  enterRule(_localctx, 18, TestFlowDSLParser::RuleRebindDecl);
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
    setState(226);
    match(TestFlowDSLParser::REBIND_KW);
    setState(227);
    stepId();
    setState(228);
    match(TestFlowDSLParser::WHEN_KW);
    setState(229);
    match(TestFlowDSLParser::LPAREN);
    setState(230);
    conditionExpr(0);
    setState(231);
    match(TestFlowDSLParser::RPAREN);
    setState(232);
    match(TestFlowDSLParser::PARAM_KW);
    setState(233);
    match(TestFlowDSLParser::IDENT);
    setState(234);
    match(TestFlowDSLParser::EQ);
    setState(235);
    pathExpr();
    setState(251);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::READINESS_KW) {
      setState(236);
      match(TestFlowDSLParser::READINESS_KW);
      setState(237);
      match(TestFlowDSLParser::LBRACE);
      setState(248);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (((((_la - 60) & ~ 0x3fULL) == 0) &&
        ((1ULL << (_la - 60)) & ((1ULL << (TestFlowDSLParser::LPAREN - 60))
        | (1ULL << (TestFlowDSLParser::RESOURCE_PATH - 60))
        | (1ULL << (TestFlowDSLParser::PARAM_REF - 60))
        | (1ULL << (TestFlowDSLParser::STRING - 60)))) != 0)) {
        setState(238);
        conditionExpr(0);
        setState(245);
        _errHandler->sync(this);
        _la = _input->LA(1);
        while (((((_la - 60) & ~ 0x3fULL) == 0) &&
          ((1ULL << (_la - 60)) & ((1ULL << (TestFlowDSLParser::LPAREN - 60))
          | (1ULL << (TestFlowDSLParser::COMMA - 60))
          | (1ULL << (TestFlowDSLParser::RESOURCE_PATH - 60))
          | (1ULL << (TestFlowDSLParser::PARAM_REF - 60))
          | (1ULL << (TestFlowDSLParser::STRING - 60)))) != 0)) {
          setState(240);
          _errHandler->sync(this);

          _la = _input->LA(1);
          if (_la == TestFlowDSLParser::COMMA) {
            setState(239);
            match(TestFlowDSLParser::COMMA);
          }
          setState(242);
          conditionExpr(0);
          setState(247);
          _errHandler->sync(this);
          _la = _input->LA(1);
        }
      }
      setState(250);
      match(TestFlowDSLParser::RBRACE);
    }
    setState(254);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(253);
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

//----------------- EventWatcherDeclContext ------------------------------------------------------------------

TestFlowDSLParser::EventWatcherDeclContext::EventWatcherDeclContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::EventWatcherDeclContext::WHEN_KW() {
  return getToken(TestFlowDSLParser::WHEN_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::EventWatcherDeclContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::EventWatcherDeclContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::EventWatcherDeclContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}

tree::TerminalNode* TestFlowDSLParser::EventWatcherDeclContext::ARROW() {
  return getToken(TestFlowDSLParser::ARROW, 0);
}

TestFlowDSLParser::ActionBodyContext* TestFlowDSLParser::EventWatcherDeclContext::actionBody() {
  return getRuleContext<TestFlowDSLParser::ActionBodyContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::EventWatcherDeclContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::EventWatcherDeclContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::EventWatcherDeclContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::EventWatcherDeclContext::DELAY_KW() {
  return getToken(TestFlowDSLParser::DELAY_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::EventWatcherDeclContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

TestFlowDSLParser::BracketTargetContext* TestFlowDSLParser::EventWatcherDeclContext::bracketTarget() {
  return getRuleContext<TestFlowDSLParser::BracketTargetContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::EventWatcherDeclContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}

std::vector<TestFlowDSLParser::StageItemContext *> TestFlowDSLParser::EventWatcherDeclContext::stageItem() {
  return getRuleContexts<TestFlowDSLParser::StageItemContext>();
}

TestFlowDSLParser::StageItemContext* TestFlowDSLParser::EventWatcherDeclContext::stageItem(size_t i) {
  return getRuleContext<TestFlowDSLParser::StageItemContext>(i);
}


size_t TestFlowDSLParser::EventWatcherDeclContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleEventWatcherDecl;
}


std::any TestFlowDSLParser::EventWatcherDeclContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitEventWatcherDecl(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::EventWatcherDeclContext* TestFlowDSLParser::eventWatcherDecl() {
  EventWatcherDeclContext *_localctx = _tracker.createInstance<EventWatcherDeclContext>(_ctx, getState());
  enterRule(_localctx, 20, TestFlowDSLParser::RuleEventWatcherDecl);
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
    setState(256);
    match(TestFlowDSLParser::WHEN_KW);
    setState(258);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::INTEGER

    || _la == TestFlowDSLParser::IDENT) {
      setState(257);
      stepId();
    }
    setState(260);
    match(TestFlowDSLParser::LPAREN);
    setState(261);
    conditionExpr(0);
    setState(262);
    match(TestFlowDSLParser::RPAREN);
    setState(265);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::DELAY_KW) {
      setState(263);
      match(TestFlowDSLParser::DELAY_KW);
      setState(264);
      durationVal();
    }
    setState(283);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::ARROW: {
        setState(267);
        match(TestFlowDSLParser::ARROW);
        setState(269);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::LBRACKET) {
          setState(268);
          bracketTarget();
        }
        setState(271);
        actionBody();
        setState(273);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::SEMI) {
          setState(272);
          match(TestFlowDSLParser::SEMI);
        }
        break;
      }

      case TestFlowDSLParser::LBRACE: {
        setState(275);
        match(TestFlowDSLParser::LBRACE);
        setState(279);
        _errHandler->sync(this);
        _la = _input->LA(1);
        while ((((_la & ~ 0x3fULL) == 0) &&
          ((1ULL << _la) & ((1ULL << TestFlowDSLParser::STEP_KW)
          | (1ULL << TestFlowDSLParser::PARALLEL_KW)
          | (1ULL << TestFlowDSLParser::IF_KW))) != 0)) {
          setState(276);
          stageItem();
          setState(281);
          _errHandler->sync(this);
          _la = _input->LA(1);
        }
        setState(282);
        match(TestFlowDSLParser::RBRACE);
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

//----------------- StageItemContext ------------------------------------------------------------------

TestFlowDSLParser::StageItemContext::StageItemContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::StepStmtContext* TestFlowDSLParser::StageItemContext::stepStmt() {
  return getRuleContext<TestFlowDSLParser::StepStmtContext>(0);
}

TestFlowDSLParser::ParallelBlockContext* TestFlowDSLParser::StageItemContext::parallelBlock() {
  return getRuleContext<TestFlowDSLParser::ParallelBlockContext>(0);
}

TestFlowDSLParser::IfBlockContext* TestFlowDSLParser::StageItemContext::ifBlock() {
  return getRuleContext<TestFlowDSLParser::IfBlockContext>(0);
}


size_t TestFlowDSLParser::StageItemContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleStageItem;
}


std::any TestFlowDSLParser::StageItemContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitStageItem(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::StageItemContext* TestFlowDSLParser::stageItem() {
  StageItemContext *_localctx = _tracker.createInstance<StageItemContext>(_ctx, getState());
  enterRule(_localctx, 22, TestFlowDSLParser::RuleStageItem);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(288);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STEP_KW: {
        enterOuterAlt(_localctx, 1);
        setState(285);
        stepStmt();
        break;
      }

      case TestFlowDSLParser::PARALLEL_KW: {
        enterOuterAlt(_localctx, 2);
        setState(286);
        parallelBlock();
        break;
      }

      case TestFlowDSLParser::IF_KW: {
        enterOuterAlt(_localctx, 3);
        setState(287);
        ifBlock();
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

//----------------- TimeWindowClauseContext ------------------------------------------------------------------

TestFlowDSLParser::TimeWindowClauseContext::TimeWindowClauseContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::TimeWindowClauseContext::WINDOW_KW() {
  return getToken(TestFlowDSLParser::WINDOW_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::TimeWindowClauseContext::LBRACKET() {
  return getToken(TestFlowDSLParser::LBRACKET, 0);
}

std::vector<TestFlowDSLParser::DurationValContext *> TestFlowDSLParser::TimeWindowClauseContext::durationVal() {
  return getRuleContexts<TestFlowDSLParser::DurationValContext>();
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::TimeWindowClauseContext::durationVal(size_t i) {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::TimeWindowClauseContext::COMMA() {
  return getToken(TestFlowDSLParser::COMMA, 0);
}

tree::TerminalNode* TestFlowDSLParser::TimeWindowClauseContext::RBRACKET() {
  return getToken(TestFlowDSLParser::RBRACKET, 0);
}

tree::TerminalNode* TestFlowDSLParser::TimeWindowClauseContext::AFTER_KW() {
  return getToken(TestFlowDSLParser::AFTER_KW, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::TimeWindowClauseContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}


size_t TestFlowDSLParser::TimeWindowClauseContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleTimeWindowClause;
}


std::any TestFlowDSLParser::TimeWindowClauseContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitTimeWindowClause(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::TimeWindowClauseContext* TestFlowDSLParser::timeWindowClause() {
  TimeWindowClauseContext *_localctx = _tracker.createInstance<TimeWindowClauseContext>(_ctx, getState());
  enterRule(_localctx, 24, TestFlowDSLParser::RuleTimeWindowClause);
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
    setState(290);
    match(TestFlowDSLParser::WINDOW_KW);
    setState(291);
    match(TestFlowDSLParser::LBRACKET);
    setState(292);
    durationVal();
    setState(293);
    match(TestFlowDSLParser::COMMA);
    setState(294);
    durationVal();
    setState(295);
    match(TestFlowDSLParser::RBRACKET);
    setState(298);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::AFTER_KW) {
      setState(296);
      match(TestFlowDSLParser::AFTER_KW);
      setState(297);
      stepId();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- StepModifierContext ------------------------------------------------------------------

TestFlowDSLParser::StepModifierContext::StepModifierContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::StepModifierContext::TEST_ITEM_KW() {
  return getToken(TestFlowDSLParser::TEST_ITEM_KW, 0);
}

TestFlowDSLParser::TextValueContext* TestFlowDSLParser::StepModifierContext::textValue() {
  return getRuleContext<TestFlowDSLParser::TextValueContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::StepModifierContext::OPTIONAL_KW() {
  return getToken(TestFlowDSLParser::OPTIONAL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::StepModifierContext::SIDE_EFFECT_KW() {
  return getToken(TestFlowDSLParser::SIDE_EFFECT_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::StepModifierContext::PAIR_KW() {
  return getToken(TestFlowDSLParser::PAIR_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::StepModifierContext::GATE_KW() {
  return getToken(TestFlowDSLParser::GATE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::StepModifierContext::LPAREN() {
  return getToken(TestFlowDSLParser::LPAREN, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::StepModifierContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::StepModifierContext::RPAREN() {
  return getToken(TestFlowDSLParser::RPAREN, 0);
}


size_t TestFlowDSLParser::StepModifierContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleStepModifier;
}


std::any TestFlowDSLParser::StepModifierContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitStepModifier(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::StepModifierContext* TestFlowDSLParser::stepModifier() {
  StepModifierContext *_localctx = _tracker.createInstance<StepModifierContext>(_ctx, getState());
  enterRule(_localctx, 26, TestFlowDSLParser::RuleStepModifier);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(312);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::TEST_ITEM_KW: {
        enterOuterAlt(_localctx, 1);
        setState(300);
        match(TestFlowDSLParser::TEST_ITEM_KW);
        setState(301);
        textValue();
        break;
      }

      case TestFlowDSLParser::OPTIONAL_KW: {
        enterOuterAlt(_localctx, 2);
        setState(302);
        match(TestFlowDSLParser::OPTIONAL_KW);
        break;
      }

      case TestFlowDSLParser::SIDE_EFFECT_KW: {
        enterOuterAlt(_localctx, 3);
        setState(303);
        match(TestFlowDSLParser::SIDE_EFFECT_KW);
        setState(304);
        textValue();
        break;
      }

      case TestFlowDSLParser::PAIR_KW: {
        enterOuterAlt(_localctx, 4);
        setState(305);
        match(TestFlowDSLParser::PAIR_KW);
        setState(306);
        textValue();
        break;
      }

      case TestFlowDSLParser::GATE_KW: {
        enterOuterAlt(_localctx, 5);
        setState(307);
        match(TestFlowDSLParser::GATE_KW);
        setState(308);
        match(TestFlowDSLParser::LPAREN);
        setState(309);
        conditionExpr(0);
        setState(310);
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

//----------------- StepStmtContext ------------------------------------------------------------------

TestFlowDSLParser::StepStmtContext::StepStmtContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::StepStmtContext::STEP_KW() {
  return getToken(TestFlowDSLParser::STEP_KW, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::StepStmtContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

TestFlowDSLParser::BracketTargetContext* TestFlowDSLParser::StepStmtContext::bracketTarget() {
  return getRuleContext<TestFlowDSLParser::BracketTargetContext>(0);
}

TestFlowDSLParser::ActionBodyContext* TestFlowDSLParser::StepStmtContext::actionBody() {
  return getRuleContext<TestFlowDSLParser::ActionBodyContext>(0);
}

std::vector<TestFlowDSLParser::TimeWindowClauseContext *> TestFlowDSLParser::StepStmtContext::timeWindowClause() {
  return getRuleContexts<TestFlowDSLParser::TimeWindowClauseContext>();
}

TestFlowDSLParser::TimeWindowClauseContext* TestFlowDSLParser::StepStmtContext::timeWindowClause(size_t i) {
  return getRuleContext<TestFlowDSLParser::TimeWindowClauseContext>(i);
}

std::vector<TestFlowDSLParser::StepModifierContext *> TestFlowDSLParser::StepStmtContext::stepModifier() {
  return getRuleContexts<TestFlowDSLParser::StepModifierContext>();
}

TestFlowDSLParser::StepModifierContext* TestFlowDSLParser::StepStmtContext::stepModifier(size_t i) {
  return getRuleContext<TestFlowDSLParser::StepModifierContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::StepStmtContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}


size_t TestFlowDSLParser::StepStmtContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleStepStmt;
}


std::any TestFlowDSLParser::StepStmtContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitStepStmt(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::StepStmtContext* TestFlowDSLParser::stepStmt() {
  StepStmtContext *_localctx = _tracker.createInstance<StepStmtContext>(_ctx, getState());
  enterRule(_localctx, 28, TestFlowDSLParser::RuleStepStmt);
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
    match(TestFlowDSLParser::STEP_KW);
    setState(315);
    stepId();
    setState(316);
    bracketTarget();
    setState(321);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::WINDOW_KW)
      | (1ULL << TestFlowDSLParser::TEST_ITEM_KW)
      | (1ULL << TestFlowDSLParser::OPTIONAL_KW)
      | (1ULL << TestFlowDSLParser::SIDE_EFFECT_KW)
      | (1ULL << TestFlowDSLParser::PAIR_KW)
      | (1ULL << TestFlowDSLParser::GATE_KW))) != 0)) {
      setState(319);
      _errHandler->sync(this);
      switch (_input->LA(1)) {
        case TestFlowDSLParser::WINDOW_KW: {
          setState(317);
          timeWindowClause();
          break;
        }

        case TestFlowDSLParser::TEST_ITEM_KW:
        case TestFlowDSLParser::OPTIONAL_KW:
        case TestFlowDSLParser::SIDE_EFFECT_KW:
        case TestFlowDSLParser::PAIR_KW:
        case TestFlowDSLParser::GATE_KW: {
          setState(318);
          stepModifier();
          break;
        }

      default:
        throw NoViableAltException(this);
      }
      setState(323);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(324);
    actionBody();
    setState(328);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::TEST_ITEM_KW)
      | (1ULL << TestFlowDSLParser::OPTIONAL_KW)
      | (1ULL << TestFlowDSLParser::SIDE_EFFECT_KW)
      | (1ULL << TestFlowDSLParser::PAIR_KW)
      | (1ULL << TestFlowDSLParser::GATE_KW))) != 0)) {
      setState(325);
      stepModifier();
      setState(330);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(332);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(331);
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

//----------------- LegacyBranchStmtContext ------------------------------------------------------------------

TestFlowDSLParser::LegacyBranchStmtContext::LegacyBranchStmtContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::BracketTargetContext* TestFlowDSLParser::LegacyBranchStmtContext::bracketTarget() {
  return getRuleContext<TestFlowDSLParser::BracketTargetContext>(0);
}

TestFlowDSLParser::ActionBodyContext* TestFlowDSLParser::LegacyBranchStmtContext::actionBody() {
  return getRuleContext<TestFlowDSLParser::ActionBodyContext>(0);
}

std::vector<TestFlowDSLParser::TimeWindowClauseContext *> TestFlowDSLParser::LegacyBranchStmtContext::timeWindowClause() {
  return getRuleContexts<TestFlowDSLParser::TimeWindowClauseContext>();
}

TestFlowDSLParser::TimeWindowClauseContext* TestFlowDSLParser::LegacyBranchStmtContext::timeWindowClause(size_t i) {
  return getRuleContext<TestFlowDSLParser::TimeWindowClauseContext>(i);
}

std::vector<TestFlowDSLParser::StepModifierContext *> TestFlowDSLParser::LegacyBranchStmtContext::stepModifier() {
  return getRuleContexts<TestFlowDSLParser::StepModifierContext>();
}

TestFlowDSLParser::StepModifierContext* TestFlowDSLParser::LegacyBranchStmtContext::stepModifier(size_t i) {
  return getRuleContext<TestFlowDSLParser::StepModifierContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::LegacyBranchStmtContext::SEMI() {
  return getToken(TestFlowDSLParser::SEMI, 0);
}


size_t TestFlowDSLParser::LegacyBranchStmtContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleLegacyBranchStmt;
}


std::any TestFlowDSLParser::LegacyBranchStmtContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitLegacyBranchStmt(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::LegacyBranchStmtContext* TestFlowDSLParser::legacyBranchStmt() {
  LegacyBranchStmtContext *_localctx = _tracker.createInstance<LegacyBranchStmtContext>(_ctx, getState());
  enterRule(_localctx, 30, TestFlowDSLParser::RuleLegacyBranchStmt);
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
    setState(334);
    bracketTarget();
    setState(339);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::WINDOW_KW)
      | (1ULL << TestFlowDSLParser::TEST_ITEM_KW)
      | (1ULL << TestFlowDSLParser::OPTIONAL_KW)
      | (1ULL << TestFlowDSLParser::SIDE_EFFECT_KW)
      | (1ULL << TestFlowDSLParser::PAIR_KW)
      | (1ULL << TestFlowDSLParser::GATE_KW))) != 0)) {
      setState(337);
      _errHandler->sync(this);
      switch (_input->LA(1)) {
        case TestFlowDSLParser::WINDOW_KW: {
          setState(335);
          timeWindowClause();
          break;
        }

        case TestFlowDSLParser::TEST_ITEM_KW:
        case TestFlowDSLParser::OPTIONAL_KW:
        case TestFlowDSLParser::SIDE_EFFECT_KW:
        case TestFlowDSLParser::PAIR_KW:
        case TestFlowDSLParser::GATE_KW: {
          setState(336);
          stepModifier();
          break;
        }

      default:
        throw NoViableAltException(this);
      }
      setState(341);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(342);
    actionBody();
    setState(346);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::TEST_ITEM_KW)
      | (1ULL << TestFlowDSLParser::OPTIONAL_KW)
      | (1ULL << TestFlowDSLParser::SIDE_EFFECT_KW)
      | (1ULL << TestFlowDSLParser::PAIR_KW)
      | (1ULL << TestFlowDSLParser::GATE_KW))) != 0)) {
      setState(343);
      stepModifier();
      setState(348);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(350);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(349);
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

//----------------- ParallelBlockContext ------------------------------------------------------------------

TestFlowDSLParser::ParallelBlockContext::ParallelBlockContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::PARALLEL_KW() {
  return getToken(TestFlowDSLParser::PARALLEL_KW, 0);
}

TestFlowDSLParser::StepIdContext* TestFlowDSLParser::ParallelBlockContext::stepId() {
  return getRuleContext<TestFlowDSLParser::StepIdContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::LBRACE() {
  return getToken(TestFlowDSLParser::LBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::RBRACE() {
  return getToken(TestFlowDSLParser::RBRACE, 0);
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::ParallelBlockContext::SYNC_TOL_KW() {
  return getTokens(TestFlowDSLParser::SYNC_TOL_KW);
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::SYNC_TOL_KW(size_t i) {
  return getToken(TestFlowDSLParser::SYNC_TOL_KW, i);
}

std::vector<TestFlowDSLParser::DurationValContext *> TestFlowDSLParser::ParallelBlockContext::durationVal() {
  return getRuleContexts<TestFlowDSLParser::DurationValContext>();
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::ParallelBlockContext::durationVal(size_t i) {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(i);
}

std::vector<TestFlowDSLParser::StepModifierContext *> TestFlowDSLParser::ParallelBlockContext::stepModifier() {
  return getRuleContexts<TestFlowDSLParser::StepModifierContext>();
}

TestFlowDSLParser::StepModifierContext* TestFlowDSLParser::ParallelBlockContext::stepModifier(size_t i) {
  return getRuleContext<TestFlowDSLParser::StepModifierContext>(i);
}

std::vector<TestFlowDSLParser::ParallelItemContext *> TestFlowDSLParser::ParallelBlockContext::parallelItem() {
  return getRuleContexts<TestFlowDSLParser::ParallelItemContext>();
}

TestFlowDSLParser::ParallelItemContext* TestFlowDSLParser::ParallelBlockContext::parallelItem(size_t i) {
  return getRuleContext<TestFlowDSLParser::ParallelItemContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::ParallelBlockContext::COLON() {
  return getToken(TestFlowDSLParser::COLON, 0);
}

std::vector<TestFlowDSLParser::LegacyBranchStmtContext *> TestFlowDSLParser::ParallelBlockContext::legacyBranchStmt() {
  return getRuleContexts<TestFlowDSLParser::LegacyBranchStmtContext>();
}

TestFlowDSLParser::LegacyBranchStmtContext* TestFlowDSLParser::ParallelBlockContext::legacyBranchStmt(size_t i) {
  return getRuleContext<TestFlowDSLParser::LegacyBranchStmtContext>(i);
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
  enterRule(_localctx, 32, TestFlowDSLParser::RuleParallelBlock);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(395);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 53, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(352);
      match(TestFlowDSLParser::PARALLEL_KW);
      setState(353);
      stepId();
      setState(355);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::STRING) {
        setState(354);
        match(TestFlowDSLParser::STRING);
      }
      setState(362);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::SYNC_TOL_KW)
        | (1ULL << TestFlowDSLParser::TEST_ITEM_KW)
        | (1ULL << TestFlowDSLParser::OPTIONAL_KW)
        | (1ULL << TestFlowDSLParser::SIDE_EFFECT_KW)
        | (1ULL << TestFlowDSLParser::PAIR_KW)
        | (1ULL << TestFlowDSLParser::GATE_KW))) != 0)) {
        setState(360);
        _errHandler->sync(this);
        switch (_input->LA(1)) {
          case TestFlowDSLParser::SYNC_TOL_KW: {
            setState(357);
            match(TestFlowDSLParser::SYNC_TOL_KW);
            setState(358);
            durationVal();
            break;
          }

          case TestFlowDSLParser::TEST_ITEM_KW:
          case TestFlowDSLParser::OPTIONAL_KW:
          case TestFlowDSLParser::SIDE_EFFECT_KW:
          case TestFlowDSLParser::PAIR_KW:
          case TestFlowDSLParser::GATE_KW: {
            setState(359);
            stepModifier();
            break;
          }

        default:
          throw NoViableAltException(this);
        }
        setState(364);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(365);
      match(TestFlowDSLParser::LBRACE);
      setState(369);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == TestFlowDSLParser::STEP_KW

      || _la == TestFlowDSLParser::LBRACKET) {
        setState(366);
        parallelItem();
        setState(371);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(372);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(374);
      match(TestFlowDSLParser::PARALLEL_KW);
      setState(375);
      stepId();
      setState(377);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::STRING) {
        setState(376);
        match(TestFlowDSLParser::STRING);
      }
      setState(384);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::SYNC_TOL_KW)
        | (1ULL << TestFlowDSLParser::TEST_ITEM_KW)
        | (1ULL << TestFlowDSLParser::OPTIONAL_KW)
        | (1ULL << TestFlowDSLParser::SIDE_EFFECT_KW)
        | (1ULL << TestFlowDSLParser::PAIR_KW)
        | (1ULL << TestFlowDSLParser::GATE_KW))) != 0)) {
        setState(382);
        _errHandler->sync(this);
        switch (_input->LA(1)) {
          case TestFlowDSLParser::SYNC_TOL_KW: {
            setState(379);
            match(TestFlowDSLParser::SYNC_TOL_KW);
            setState(380);
            durationVal();
            break;
          }

          case TestFlowDSLParser::TEST_ITEM_KW:
          case TestFlowDSLParser::OPTIONAL_KW:
          case TestFlowDSLParser::SIDE_EFFECT_KW:
          case TestFlowDSLParser::PAIR_KW:
          case TestFlowDSLParser::GATE_KW: {
            setState(381);
            stepModifier();
            break;
          }

        default:
          throw NoViableAltException(this);
        }
        setState(386);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(388);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COLON) {
        setState(387);
        match(TestFlowDSLParser::COLON);
      }
      setState(391); 
      _errHandler->sync(this);
      _la = _input->LA(1);
      do {
        setState(390);
        legacyBranchStmt();
        setState(393); 
        _errHandler->sync(this);
        _la = _input->LA(1);
      } while (_la == TestFlowDSLParser::LBRACKET);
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

//----------------- ParallelItemContext ------------------------------------------------------------------

TestFlowDSLParser::ParallelItemContext::ParallelItemContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::StepStmtContext* TestFlowDSLParser::ParallelItemContext::stepStmt() {
  return getRuleContext<TestFlowDSLParser::StepStmtContext>(0);
}

TestFlowDSLParser::LegacyBranchStmtContext* TestFlowDSLParser::ParallelItemContext::legacyBranchStmt() {
  return getRuleContext<TestFlowDSLParser::LegacyBranchStmtContext>(0);
}


size_t TestFlowDSLParser::ParallelItemContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleParallelItem;
}


std::any TestFlowDSLParser::ParallelItemContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitParallelItem(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ParallelItemContext* TestFlowDSLParser::parallelItem() {
  ParallelItemContext *_localctx = _tracker.createInstance<ParallelItemContext>(_ctx, getState());
  enterRule(_localctx, 34, TestFlowDSLParser::RuleParallelItem);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(399);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STEP_KW: {
        enterOuterAlt(_localctx, 1);
        setState(397);
        stepStmt();
        break;
      }

      case TestFlowDSLParser::LBRACKET: {
        enterOuterAlt(_localctx, 2);
        setState(398);
        legacyBranchStmt();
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

std::vector<TestFlowDSLParser::StageItemContext *> TestFlowDSLParser::IfBlockContext::stageItem() {
  return getRuleContexts<TestFlowDSLParser::StageItemContext>();
}

TestFlowDSLParser::StageItemContext* TestFlowDSLParser::IfBlockContext::stageItem(size_t i) {
  return getRuleContext<TestFlowDSLParser::StageItemContext>(i);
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
  enterRule(_localctx, 36, TestFlowDSLParser::RuleIfBlock);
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
    setState(401);
    match(TestFlowDSLParser::IF_KW);
    setState(403);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::INTEGER

    || _la == TestFlowDSLParser::IDENT) {
      setState(402);
      stepId();
    }
    setState(405);
    match(TestFlowDSLParser::LPAREN);
    setState(406);
    conditionExpr(0);
    setState(407);
    match(TestFlowDSLParser::RPAREN);
    setState(408);
    match(TestFlowDSLParser::LBRACE);
    setState(412);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::STEP_KW)
      | (1ULL << TestFlowDSLParser::PARALLEL_KW)
      | (1ULL << TestFlowDSLParser::IF_KW))) != 0)) {
      setState(409);
      stageItem();
      setState(414);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(415);
    match(TestFlowDSLParser::RBRACE);
    setState(417);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::ELSE_KW) {
      setState(416);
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

std::vector<TestFlowDSLParser::StageItemContext *> TestFlowDSLParser::ElseClauseContext::stageItem() {
  return getRuleContexts<TestFlowDSLParser::StageItemContext>();
}

TestFlowDSLParser::StageItemContext* TestFlowDSLParser::ElseClauseContext::stageItem(size_t i) {
  return getRuleContext<TestFlowDSLParser::StageItemContext>(i);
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
  enterRule(_localctx, 38, TestFlowDSLParser::RuleElseClause);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(430);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 59, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(419);
      match(TestFlowDSLParser::ELSE_KW);
      setState(420);
      match(TestFlowDSLParser::LBRACE);
      setState(424);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::STEP_KW)
        | (1ULL << TestFlowDSLParser::PARALLEL_KW)
        | (1ULL << TestFlowDSLParser::IF_KW))) != 0)) {
        setState(421);
        stageItem();
        setState(426);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(427);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(428);
      match(TestFlowDSLParser::ELSE_KW);
      setState(429);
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

//----------------- ActionBodyContext ------------------------------------------------------------------

TestFlowDSLParser::ActionBodyContext::ActionBodyContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

TestFlowDSLParser::CallActionContext* TestFlowDSLParser::ActionBodyContext::callAction() {
  return getRuleContext<TestFlowDSLParser::CallActionContext>(0);
}

TestFlowDSLParser::FaultActionContext* TestFlowDSLParser::ActionBodyContext::faultAction() {
  return getRuleContext<TestFlowDSLParser::FaultActionContext>(0);
}

TestFlowDSLParser::WaitActionContext* TestFlowDSLParser::ActionBodyContext::waitAction() {
  return getRuleContext<TestFlowDSLParser::WaitActionContext>(0);
}

TestFlowDSLParser::WaitUntilActionContext* TestFlowDSLParser::ActionBodyContext::waitUntilAction() {
  return getRuleContext<TestFlowDSLParser::WaitUntilActionContext>(0);
}

TestFlowDSLParser::DrmsActionContext* TestFlowDSLParser::ActionBodyContext::drmsAction() {
  return getRuleContext<TestFlowDSLParser::DrmsActionContext>(0);
}

TestFlowDSLParser::AssertActionContext* TestFlowDSLParser::ActionBodyContext::assertAction() {
  return getRuleContext<TestFlowDSLParser::AssertActionContext>(0);
}


size_t TestFlowDSLParser::ActionBodyContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleActionBody;
}


std::any TestFlowDSLParser::ActionBodyContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitActionBody(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ActionBodyContext* TestFlowDSLParser::actionBody() {
  ActionBodyContext *_localctx = _tracker.createInstance<ActionBodyContext>(_ctx, getState());
  enterRule(_localctx, 40, TestFlowDSLParser::RuleActionBody);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(438);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::CALL_KW: {
        enterOuterAlt(_localctx, 1);
        setState(432);
        callAction();
        break;
      }

      case TestFlowDSLParser::FAULT_KW: {
        enterOuterAlt(_localctx, 2);
        setState(433);
        faultAction();
        break;
      }

      case TestFlowDSLParser::WAIT_KW: {
        enterOuterAlt(_localctx, 3);
        setState(434);
        waitAction();
        break;
      }

      case TestFlowDSLParser::WAIT_UNTIL_KW: {
        enterOuterAlt(_localctx, 4);
        setState(435);
        waitUntilAction();
        break;
      }

      case TestFlowDSLParser::DRMS_RAW_STMT:
      case TestFlowDSLParser::DRMS_KW: {
        enterOuterAlt(_localctx, 5);
        setState(436);
        drmsAction();
        break;
      }

      case TestFlowDSLParser::ASSERT_KW: {
        enterOuterAlt(_localctx, 6);
        setState(437);
        assertAction();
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

//----------------- CallActionContext ------------------------------------------------------------------

TestFlowDSLParser::CallActionContext::CallActionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::CallActionContext::CALL_KW() {
  return getToken(TestFlowDSLParser::CALL_KW, 0);
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::CallActionContext::pathExpr() {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(0);
}

TestFlowDSLParser::JsonObjectContext* TestFlowDSLParser::CallActionContext::jsonObject() {
  return getRuleContext<TestFlowDSLParser::JsonObjectContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::CallActionContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}


size_t TestFlowDSLParser::CallActionContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleCallAction;
}


std::any TestFlowDSLParser::CallActionContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitCallAction(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::CallActionContext* TestFlowDSLParser::callAction() {
  CallActionContext *_localctx = _tracker.createInstance<CallActionContext>(_ctx, getState());
  enterRule(_localctx, 42, TestFlowDSLParser::RuleCallAction);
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
    setState(440);
    match(TestFlowDSLParser::CALL_KW);
    setState(441);
    pathExpr();
    setState(443);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::LBRACE) {
      setState(442);
      jsonObject();
    }
    setState(446);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(445);
      match(TestFlowDSLParser::STRING);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- FaultActionContext ------------------------------------------------------------------

TestFlowDSLParser::FaultActionContext::FaultActionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::FaultActionContext::FAULT_KW() {
  return getToken(TestFlowDSLParser::FAULT_KW, 0);
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::FaultActionContext::pathExpr() {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(0);
}

TestFlowDSLParser::JsonObjectContext* TestFlowDSLParser::FaultActionContext::jsonObject() {
  return getRuleContext<TestFlowDSLParser::JsonObjectContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::FaultActionContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}


size_t TestFlowDSLParser::FaultActionContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleFaultAction;
}


std::any TestFlowDSLParser::FaultActionContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitFaultAction(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::FaultActionContext* TestFlowDSLParser::faultAction() {
  FaultActionContext *_localctx = _tracker.createInstance<FaultActionContext>(_ctx, getState());
  enterRule(_localctx, 44, TestFlowDSLParser::RuleFaultAction);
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
    setState(448);
    match(TestFlowDSLParser::FAULT_KW);
    setState(449);
    pathExpr();
    setState(451);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::LBRACE) {
      setState(450);
      jsonObject();
    }
    setState(454);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(453);
      match(TestFlowDSLParser::STRING);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- WaitActionContext ------------------------------------------------------------------

TestFlowDSLParser::WaitActionContext::WaitActionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::WaitActionContext::WAIT_KW() {
  return getToken(TestFlowDSLParser::WAIT_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::WaitActionContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::WaitActionContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}


size_t TestFlowDSLParser::WaitActionContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleWaitAction;
}


std::any TestFlowDSLParser::WaitActionContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitWaitAction(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::WaitActionContext* TestFlowDSLParser::waitAction() {
  WaitActionContext *_localctx = _tracker.createInstance<WaitActionContext>(_ctx, getState());
  enterRule(_localctx, 46, TestFlowDSLParser::RuleWaitAction);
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
    setState(456);
    match(TestFlowDSLParser::WAIT_KW);
    setState(457);
    durationVal();
    setState(459);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(458);
      match(TestFlowDSLParser::STRING);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- WaitUntilActionContext ------------------------------------------------------------------

TestFlowDSLParser::WaitUntilActionContext::WaitUntilActionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::WaitUntilActionContext::WAIT_UNTIL_KW() {
  return getToken(TestFlowDSLParser::WAIT_UNTIL_KW, 0);
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::WaitUntilActionContext::pathExpr() {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(0);
}

TestFlowDSLParser::CompareOpContext* TestFlowDSLParser::WaitUntilActionContext::compareOp() {
  return getRuleContext<TestFlowDSLParser::CompareOpContext>(0);
}

TestFlowDSLParser::LiteralValueContext* TestFlowDSLParser::WaitUntilActionContext::literalValue() {
  return getRuleContext<TestFlowDSLParser::LiteralValueContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::WaitUntilActionContext::TIMEOUT_KW() {
  return getToken(TestFlowDSLParser::TIMEOUT_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::WaitUntilActionContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::WaitUntilActionContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}


size_t TestFlowDSLParser::WaitUntilActionContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleWaitUntilAction;
}


std::any TestFlowDSLParser::WaitUntilActionContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitWaitUntilAction(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::WaitUntilActionContext* TestFlowDSLParser::waitUntilAction() {
  WaitUntilActionContext *_localctx = _tracker.createInstance<WaitUntilActionContext>(_ctx, getState());
  enterRule(_localctx, 48, TestFlowDSLParser::RuleWaitUntilAction);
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
    setState(461);
    match(TestFlowDSLParser::WAIT_UNTIL_KW);
    setState(462);
    pathExpr();
    setState(463);
    compareOp();
    setState(464);
    literalValue();
    setState(465);
    match(TestFlowDSLParser::TIMEOUT_KW);
    setState(466);
    durationVal();
    setState(468);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(467);
      match(TestFlowDSLParser::STRING);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- DrmsActionContext ------------------------------------------------------------------

TestFlowDSLParser::DrmsActionContext::DrmsActionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::DrmsActionContext::DRMS_RAW_STMT() {
  return getToken(TestFlowDSLParser::DRMS_RAW_STMT, 0);
}

tree::TerminalNode* TestFlowDSLParser::DrmsActionContext::DRMS_KW() {
  return getToken(TestFlowDSLParser::DRMS_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::DrmsActionContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

tree::TerminalNode* TestFlowDSLParser::DrmsActionContext::COLON() {
  return getToken(TestFlowDSLParser::COLON, 0);
}


size_t TestFlowDSLParser::DrmsActionContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleDrmsAction;
}


std::any TestFlowDSLParser::DrmsActionContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitDrmsAction(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::DrmsActionContext* TestFlowDSLParser::drmsAction() {
  DrmsActionContext *_localctx = _tracker.createInstance<DrmsActionContext>(_ctx, getState());
  enterRule(_localctx, 50, TestFlowDSLParser::RuleDrmsAction);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(476);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::DRMS_RAW_STMT: {
        enterOuterAlt(_localctx, 1);
        setState(470);
        match(TestFlowDSLParser::DRMS_RAW_STMT);
        break;
      }

      case TestFlowDSLParser::DRMS_KW: {
        enterOuterAlt(_localctx, 2);
        setState(471);
        match(TestFlowDSLParser::DRMS_KW);
        setState(473);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COLON) {
          setState(472);
          match(TestFlowDSLParser::COLON);
        }
        setState(475);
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

//----------------- AssertActionContext ------------------------------------------------------------------

TestFlowDSLParser::AssertActionContext::AssertActionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::AssertActionContext::ASSERT_KW() {
  return getToken(TestFlowDSLParser::ASSERT_KW, 0);
}

TestFlowDSLParser::ConditionExprContext* TestFlowDSLParser::AssertActionContext::conditionExpr() {
  return getRuleContext<TestFlowDSLParser::ConditionExprContext>(0);
}

TestFlowDSLParser::AssertTimingContext* TestFlowDSLParser::AssertActionContext::assertTiming() {
  return getRuleContext<TestFlowDSLParser::AssertTimingContext>(0);
}

TestFlowDSLParser::ObserveClauseContext* TestFlowDSLParser::AssertActionContext::observeClause() {
  return getRuleContext<TestFlowDSLParser::ObserveClauseContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::AssertActionContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}


size_t TestFlowDSLParser::AssertActionContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleAssertAction;
}


std::any TestFlowDSLParser::AssertActionContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitAssertAction(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::AssertActionContext* TestFlowDSLParser::assertAction() {
  AssertActionContext *_localctx = _tracker.createInstance<AssertActionContext>(_ctx, getState());
  enterRule(_localctx, 52, TestFlowDSLParser::RuleAssertAction);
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
    setState(478);
    match(TestFlowDSLParser::ASSERT_KW);
    setState(479);
    conditionExpr(0);
    setState(481);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::WITHIN_KW

    || _la == TestFlowDSLParser::HOLD_KW) {
      setState(480);
      assertTiming();
    }
    setState(484);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::OBSERVE_KW) {
      setState(483);
      observeClause();
    }
    setState(487);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(486);
      match(TestFlowDSLParser::STRING);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AssertTimingContext ------------------------------------------------------------------

TestFlowDSLParser::AssertTimingContext::AssertTimingContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::AssertTimingContext::WITHIN_KW() {
  return getToken(TestFlowDSLParser::WITHIN_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::AssertTimingContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::AssertTimingContext::HOLD_KW() {
  return getToken(TestFlowDSLParser::HOLD_KW, 0);
}


size_t TestFlowDSLParser::AssertTimingContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleAssertTiming;
}


std::any TestFlowDSLParser::AssertTimingContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitAssertTiming(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::AssertTimingContext* TestFlowDSLParser::assertTiming() {
  AssertTimingContext *_localctx = _tracker.createInstance<AssertTimingContext>(_ctx, getState());
  enterRule(_localctx, 54, TestFlowDSLParser::RuleAssertTiming);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(493);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::WITHIN_KW: {
        enterOuterAlt(_localctx, 1);
        setState(489);
        match(TestFlowDSLParser::WITHIN_KW);
        setState(490);
        durationVal();
        break;
      }

      case TestFlowDSLParser::HOLD_KW: {
        enterOuterAlt(_localctx, 2);
        setState(491);
        match(TestFlowDSLParser::HOLD_KW);
        setState(492);
        durationVal();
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

//----------------- ObserveClauseContext ------------------------------------------------------------------

TestFlowDSLParser::ObserveClauseContext::ObserveClauseContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::ObserveClauseContext::OBSERVE_KW() {
  return getToken(TestFlowDSLParser::OBSERVE_KW, 0);
}

TestFlowDSLParser::DurationValContext* TestFlowDSLParser::ObserveClauseContext::durationVal() {
  return getRuleContext<TestFlowDSLParser::DurationValContext>(0);
}


size_t TestFlowDSLParser::ObserveClauseContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleObserveClause;
}


std::any TestFlowDSLParser::ObserveClauseContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitObserveClause(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::ObserveClauseContext* TestFlowDSLParser::observeClause() {
  ObserveClauseContext *_localctx = _tracker.createInstance<ObserveClauseContext>(_ctx, getState());
  enterRule(_localctx, 56, TestFlowDSLParser::RuleObserveClause);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(495);
    match(TestFlowDSLParser::OBSERVE_KW);
    setState(496);
    durationVal();
   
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
    setState(504);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::LPAREN: {
        _localctx = _tracker.createInstance<CondParenContext>(_localctx);
        _ctx = _localctx;
        previousContext = _localctx;

        setState(499);
        match(TestFlowDSLParser::LPAREN);
        setState(500);
        conditionExpr(0);
        setState(501);
        match(TestFlowDSLParser::RPAREN);
        break;
      }

      case TestFlowDSLParser::RESOURCE_PATH:
      case TestFlowDSLParser::PARAM_REF:
      case TestFlowDSLParser::STRING: {
        _localctx = _tracker.createInstance<CondAtomContext>(_localctx);
        _ctx = _localctx;
        previousContext = _localctx;
        setState(503);
        atomicCondition();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    _ctx->stop = _input->LT(-1);
    setState(514);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 75, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        setState(512);
        _errHandler->sync(this);
        switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 74, _ctx)) {
        case 1: {
          auto newContext = _tracker.createInstance<CondAndContext>(_tracker.createInstance<ConditionExprContext>(parentContext, parentState));
          _localctx = newContext;
          pushNewRecursionContext(newContext, startState, RuleConditionExpr);
          setState(506);

          if (!(precpred(_ctx, 4))) throw FailedPredicateException(this, "precpred(_ctx, 4)");
          setState(507);
          match(TestFlowDSLParser::AND);
          setState(508);
          conditionExpr(5);
          break;
        }

        case 2: {
          auto newContext = _tracker.createInstance<CondOrContext>(_tracker.createInstance<ConditionExprContext>(parentContext, parentState));
          _localctx = newContext;
          pushNewRecursionContext(newContext, startState, RuleConditionExpr);
          setState(509);

          if (!(precpred(_ctx, 3))) throw FailedPredicateException(this, "precpred(_ctx, 3)");
          setState(510);
          match(TestFlowDSLParser::OR);
          setState(511);
          conditionExpr(4);
          break;
        }

        default:
          break;
        } 
      }
      setState(516);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 75, _ctx);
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

std::vector<TestFlowDSLParser::PathExprContext *> TestFlowDSLParser::CondAbsDiffContext::pathExpr() {
  return getRuleContexts<TestFlowDSLParser::PathExprContext>();
}

TestFlowDSLParser::PathExprContext* TestFlowDSLParser::CondAbsDiffContext::pathExpr(size_t i) {
  return getRuleContext<TestFlowDSLParser::PathExprContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::CondAbsDiffContext::ERR_LE_KW() {
  return getToken(TestFlowDSLParser::ERR_LE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::CondAbsDiffContext::COLON() {
  return getToken(TestFlowDSLParser::COLON, 0);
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

TestFlowDSLParser::LiteralValueContext* TestFlowDSLParser::CondCompareContext::literalValue() {
  return getRuleContext<TestFlowDSLParser::LiteralValueContext>(0);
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
    setState(527);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 76, _ctx)) {
    case 1: {
      _localctx = _tracker.createInstance<TestFlowDSLParser::CondAbsDiffContext>(_localctx);
      enterOuterAlt(_localctx, 1);
      setState(517);
      pathExpr();
      setState(518);
      match(TestFlowDSLParser::ERR_LE_KW);
      setState(519);
      pathExpr();
      setState(520);
      match(TestFlowDSLParser::COLON);
      setState(521);
      scalarNumber();
      break;
    }

    case 2: {
      _localctx = _tracker.createInstance<TestFlowDSLParser::CondCompareContext>(_localctx);
      enterOuterAlt(_localctx, 2);
      setState(523);
      pathExpr();
      setState(524);
      compareOp();
      setState(525);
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
  enterRule(_localctx, 62, TestFlowDSLParser::RuleCompareOp);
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
    setState(529);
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

//----------------- NodeListContext ------------------------------------------------------------------

TestFlowDSLParser::NodeListContext::NodeListContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::NodeListContext::LBRACKET() {
  return getToken(TestFlowDSLParser::LBRACKET, 0);
}

std::vector<TestFlowDSLParser::NodeRefContext *> TestFlowDSLParser::NodeListContext::nodeRef() {
  return getRuleContexts<TestFlowDSLParser::NodeRefContext>();
}

TestFlowDSLParser::NodeRefContext* TestFlowDSLParser::NodeListContext::nodeRef(size_t i) {
  return getRuleContext<TestFlowDSLParser::NodeRefContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::NodeListContext::RBRACKET() {
  return getToken(TestFlowDSLParser::RBRACKET, 0);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::NodeListContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::NodeListContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::NodeListContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleNodeList;
}


std::any TestFlowDSLParser::NodeListContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitNodeList(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::NodeListContext* TestFlowDSLParser::nodeList() {
  NodeListContext *_localctx = _tracker.createInstance<NodeListContext>(_ctx, getState());
  enterRule(_localctx, 64, TestFlowDSLParser::RuleNodeList);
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
    setState(531);
    match(TestFlowDSLParser::LBRACKET);
    setState(532);
    nodeRef();
    setState(537);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == TestFlowDSLParser::COMMA) {
      setState(533);
      match(TestFlowDSLParser::COMMA);
      setState(534);
      nodeRef();
      setState(539);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(540);
    match(TestFlowDSLParser::RBRACKET);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- BracketTargetContext ------------------------------------------------------------------

TestFlowDSLParser::BracketTargetContext::BracketTargetContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::BracketTargetContext::LBRACKET() {
  return getToken(TestFlowDSLParser::LBRACKET, 0);
}

std::vector<TestFlowDSLParser::NodeRefContext *> TestFlowDSLParser::BracketTargetContext::nodeRef() {
  return getRuleContexts<TestFlowDSLParser::NodeRefContext>();
}

TestFlowDSLParser::NodeRefContext* TestFlowDSLParser::BracketTargetContext::nodeRef(size_t i) {
  return getRuleContext<TestFlowDSLParser::NodeRefContext>(i);
}

tree::TerminalNode* TestFlowDSLParser::BracketTargetContext::RBRACKET() {
  return getToken(TestFlowDSLParser::RBRACKET, 0);
}

std::vector<tree::TerminalNode *> TestFlowDSLParser::BracketTargetContext::COMMA() {
  return getTokens(TestFlowDSLParser::COMMA);
}

tree::TerminalNode* TestFlowDSLParser::BracketTargetContext::COMMA(size_t i) {
  return getToken(TestFlowDSLParser::COMMA, i);
}


size_t TestFlowDSLParser::BracketTargetContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleBracketTarget;
}


std::any TestFlowDSLParser::BracketTargetContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitBracketTarget(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::BracketTargetContext* TestFlowDSLParser::bracketTarget() {
  BracketTargetContext *_localctx = _tracker.createInstance<BracketTargetContext>(_ctx, getState());
  enterRule(_localctx, 66, TestFlowDSLParser::RuleBracketTarget);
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
    setState(542);
    match(TestFlowDSLParser::LBRACKET);
    setState(543);
    nodeRef();
    setState(548);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == TestFlowDSLParser::COMMA) {
      setState(544);
      match(TestFlowDSLParser::COMMA);
      setState(545);
      nodeRef();
      setState(550);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(551);
    match(TestFlowDSLParser::RBRACKET);
   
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
  enterRule(_localctx, 68, TestFlowDSLParser::RuleNodeRef);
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
    setState(553);
    _la = _input->LA(1);
    if (!(((((_la - 67) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 67)) & ((1ULL << (TestFlowDSLParser::PARAM_REF - 67))
      | (1ULL << (TestFlowDSLParser::STRING - 67))
      | (1ULL << (TestFlowDSLParser::IDENT - 67)))) != 0))) {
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

tree::TerminalNode* TestFlowDSLParser::StepIdContext::INTEGER() {
  return getToken(TestFlowDSLParser::INTEGER, 0);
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
  enterRule(_localctx, 70, TestFlowDSLParser::RuleStepId);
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
    setState(555);
    _la = _input->LA(1);
    if (!(_la == TestFlowDSLParser::INTEGER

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

tree::TerminalNode* TestFlowDSLParser::PathExprContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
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
  enterRule(_localctx, 72, TestFlowDSLParser::RulePathExpr);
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
    setState(557);
    _la = _input->LA(1);
    if (!(((((_la - 65) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 65)) & ((1ULL << (TestFlowDSLParser::RESOURCE_PATH - 65))
      | (1ULL << (TestFlowDSLParser::PARAM_REF - 65))
      | (1ULL << (TestFlowDSLParser::STRING - 65)))) != 0))) {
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

tree::TerminalNode* TestFlowDSLParser::DurationValContext::DURATION_MS() {
  return getToken(TestFlowDSLParser::DURATION_MS, 0);
}

tree::TerminalNode* TestFlowDSLParser::DurationValContext::PARAM_DURATION_MS() {
  return getToken(TestFlowDSLParser::PARAM_DURATION_MS, 0);
}

tree::TerminalNode* TestFlowDSLParser::DurationValContext::PARAM_REF() {
  return getToken(TestFlowDSLParser::PARAM_REF, 0);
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
  enterRule(_localctx, 74, TestFlowDSLParser::RuleDurationVal);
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
    setState(559);
    _la = _input->LA(1);
    if (!(((((_la - 66) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 66)) & ((1ULL << (TestFlowDSLParser::PARAM_DURATION_MS - 66))
      | (1ULL << (TestFlowDSLParser::PARAM_REF - 66))
      | (1ULL << (TestFlowDSLParser::DURATION_MS - 66))
      | (1ULL << (TestFlowDSLParser::INTEGER - 66)))) != 0))) {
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
  enterRule(_localctx, 76, TestFlowDSLParser::RuleScalarNumber);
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
    setState(561);
    _la = _input->LA(1);
    if (!(((((_la - 67) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 67)) & ((1ULL << (TestFlowDSLParser::PARAM_REF - 67))
      | (1ULL << (TestFlowDSLParser::FLOAT - 67))
      | (1ULL << (TestFlowDSLParser::INTEGER - 67)))) != 0))) {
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

//----------------- TextValueContext ------------------------------------------------------------------

TestFlowDSLParser::TextValueContext::TextValueContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* TestFlowDSLParser::TextValueContext::STRING() {
  return getToken(TestFlowDSLParser::STRING, 0);
}

tree::TerminalNode* TestFlowDSLParser::TextValueContext::IDENT() {
  return getToken(TestFlowDSLParser::IDENT, 0);
}

tree::TerminalNode* TestFlowDSLParser::TextValueContext::PARAM_REF() {
  return getToken(TestFlowDSLParser::PARAM_REF, 0);
}


size_t TestFlowDSLParser::TextValueContext::getRuleIndex() const {
  return TestFlowDSLParser::RuleTextValue;
}


std::any TestFlowDSLParser::TextValueContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<TestFlowDSLVisitor*>(visitor))
    return parserVisitor->visitTextValue(this);
  else
    return visitor->visitChildren(this);
}

TestFlowDSLParser::TextValueContext* TestFlowDSLParser::textValue() {
  TextValueContext *_localctx = _tracker.createInstance<TextValueContext>(_ctx, getState());
  enterRule(_localctx, 78, TestFlowDSLParser::RuleTextValue);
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
    setState(563);
    _la = _input->LA(1);
    if (!(((((_la - 67) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 67)) & ((1ULL << (TestFlowDSLParser::PARAM_REF - 67))
      | (1ULL << (TestFlowDSLParser::STRING - 67))
      | (1ULL << (TestFlowDSLParser::IDENT - 67)))) != 0))) {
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
  enterRule(_localctx, 80, TestFlowDSLParser::RuleJsonObject);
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
    setState(565);
    match(TestFlowDSLParser::LBRACE);
    setState(577);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::CASE_KW)
      | (1ULL << TestFlowDSLParser::PARAM_KW)
      | (1ULL << TestFlowDSLParser::STAGE_KW)
      | (1ULL << TestFlowDSLParser::SAMPLE_KW)
      | (1ULL << TestFlowDSLParser::PERIOD_KW)
      | (1ULL << TestFlowDSLParser::STEP_KW)
      | (1ULL << TestFlowDSLParser::TIMEOUT_KW)
      | (1ULL << TestFlowDSLParser::OBSERVE_KW)
      | (1ULL << TestFlowDSLParser::WINDOW_KW)
      | (1ULL << TestFlowDSLParser::AFTER_KW)
      | (1ULL << TestFlowDSLParser::DELAY_KW)
      | (1ULL << TestFlowDSLParser::BUDGET_KW)
      | (1ULL << TestFlowDSLParser::SYNC_TOL_KW)
      | (1ULL << TestFlowDSLParser::SUBSCRIBE_KW)
      | (1ULL << TestFlowDSLParser::LEAD_KW)
      | (1ULL << TestFlowDSLParser::COVER_KW)
      | (1ULL << TestFlowDSLParser::UNTIL_COND_KW)
      | (1ULL << TestFlowDSLParser::TEST_ITEM_KW)
      | (1ULL << TestFlowDSLParser::OPTIONAL_KW)
      | (1ULL << TestFlowDSLParser::SIDE_EFFECT_KW)
      | (1ULL << TestFlowDSLParser::PAIR_KW)
      | (1ULL << TestFlowDSLParser::GATE_KW)
      | (1ULL << TestFlowDSLParser::REBIND_KW)
      | (1ULL << TestFlowDSLParser::READINESS_KW)
      | (1ULL << TestFlowDSLParser::CONTAINS_KW))) != 0) || _la == TestFlowDSLParser::STRING

    || _la == TestFlowDSLParser::IDENT) {
      setState(566);
      jsonPair();
      setState(571);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 79, _ctx);
      while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
        if (alt == 1) {
          setState(567);
          match(TestFlowDSLParser::COMMA);
          setState(568);
          jsonPair(); 
        }
        setState(573);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 79, _ctx);
      }
      setState(575);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COMMA) {
        setState(574);
        match(TestFlowDSLParser::COMMA);
      }
    }
    setState(579);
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
  enterRule(_localctx, 82, TestFlowDSLParser::RuleJsonPair);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(581);
    jsonKey();
    setState(582);
    match(TestFlowDSLParser::COLON);
    setState(583);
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

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::PARAM_KW() {
  return getToken(TestFlowDSLParser::PARAM_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::STAGE_KW() {
  return getToken(TestFlowDSLParser::STAGE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::SAMPLE_KW() {
  return getToken(TestFlowDSLParser::SAMPLE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::PERIOD_KW() {
  return getToken(TestFlowDSLParser::PERIOD_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::STEP_KW() {
  return getToken(TestFlowDSLParser::STEP_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::TIMEOUT_KW() {
  return getToken(TestFlowDSLParser::TIMEOUT_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::DELAY_KW() {
  return getToken(TestFlowDSLParser::DELAY_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::CONTAINS_KW() {
  return getToken(TestFlowDSLParser::CONTAINS_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::OBSERVE_KW() {
  return getToken(TestFlowDSLParser::OBSERVE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::WINDOW_KW() {
  return getToken(TestFlowDSLParser::WINDOW_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::AFTER_KW() {
  return getToken(TestFlowDSLParser::AFTER_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::BUDGET_KW() {
  return getToken(TestFlowDSLParser::BUDGET_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::SYNC_TOL_KW() {
  return getToken(TestFlowDSLParser::SYNC_TOL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::SUBSCRIBE_KW() {
  return getToken(TestFlowDSLParser::SUBSCRIBE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::LEAD_KW() {
  return getToken(TestFlowDSLParser::LEAD_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::COVER_KW() {
  return getToken(TestFlowDSLParser::COVER_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::UNTIL_COND_KW() {
  return getToken(TestFlowDSLParser::UNTIL_COND_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::TEST_ITEM_KW() {
  return getToken(TestFlowDSLParser::TEST_ITEM_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::OPTIONAL_KW() {
  return getToken(TestFlowDSLParser::OPTIONAL_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::SIDE_EFFECT_KW() {
  return getToken(TestFlowDSLParser::SIDE_EFFECT_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::PAIR_KW() {
  return getToken(TestFlowDSLParser::PAIR_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::GATE_KW() {
  return getToken(TestFlowDSLParser::GATE_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::REBIND_KW() {
  return getToken(TestFlowDSLParser::REBIND_KW, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonKeyContext::READINESS_KW() {
  return getToken(TestFlowDSLParser::READINESS_KW, 0);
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
  enterRule(_localctx, 84, TestFlowDSLParser::RuleJsonKey);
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
    setState(585);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::CASE_KW)
      | (1ULL << TestFlowDSLParser::PARAM_KW)
      | (1ULL << TestFlowDSLParser::STAGE_KW)
      | (1ULL << TestFlowDSLParser::SAMPLE_KW)
      | (1ULL << TestFlowDSLParser::PERIOD_KW)
      | (1ULL << TestFlowDSLParser::STEP_KW)
      | (1ULL << TestFlowDSLParser::TIMEOUT_KW)
      | (1ULL << TestFlowDSLParser::OBSERVE_KW)
      | (1ULL << TestFlowDSLParser::WINDOW_KW)
      | (1ULL << TestFlowDSLParser::AFTER_KW)
      | (1ULL << TestFlowDSLParser::DELAY_KW)
      | (1ULL << TestFlowDSLParser::BUDGET_KW)
      | (1ULL << TestFlowDSLParser::SYNC_TOL_KW)
      | (1ULL << TestFlowDSLParser::SUBSCRIBE_KW)
      | (1ULL << TestFlowDSLParser::LEAD_KW)
      | (1ULL << TestFlowDSLParser::COVER_KW)
      | (1ULL << TestFlowDSLParser::UNTIL_COND_KW)
      | (1ULL << TestFlowDSLParser::TEST_ITEM_KW)
      | (1ULL << TestFlowDSLParser::OPTIONAL_KW)
      | (1ULL << TestFlowDSLParser::SIDE_EFFECT_KW)
      | (1ULL << TestFlowDSLParser::PAIR_KW)
      | (1ULL << TestFlowDSLParser::GATE_KW)
      | (1ULL << TestFlowDSLParser::REBIND_KW)
      | (1ULL << TestFlowDSLParser::READINESS_KW)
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

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::DURATION_MS() {
  return getToken(TestFlowDSLParser::DURATION_MS, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::PARAM_DURATION_MS() {
  return getToken(TestFlowDSLParser::PARAM_DURATION_MS, 0);
}

tree::TerminalNode* TestFlowDSLParser::JsonValueContext::RESOURCE_PATH() {
  return getToken(TestFlowDSLParser::RESOURCE_PATH, 0);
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
  enterRule(_localctx, 86, TestFlowDSLParser::RuleJsonValue);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(599);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STRING: {
        enterOuterAlt(_localctx, 1);
        setState(587);
        match(TestFlowDSLParser::STRING);
        break;
      }

      case TestFlowDSLParser::FLOAT: {
        enterOuterAlt(_localctx, 2);
        setState(588);
        match(TestFlowDSLParser::FLOAT);
        break;
      }

      case TestFlowDSLParser::INTEGER: {
        enterOuterAlt(_localctx, 3);
        setState(589);
        match(TestFlowDSLParser::INTEGER);
        break;
      }

      case TestFlowDSLParser::TRUE_KW: {
        enterOuterAlt(_localctx, 4);
        setState(590);
        match(TestFlowDSLParser::TRUE_KW);
        break;
      }

      case TestFlowDSLParser::FALSE_KW: {
        enterOuterAlt(_localctx, 5);
        setState(591);
        match(TestFlowDSLParser::FALSE_KW);
        break;
      }

      case TestFlowDSLParser::NULL_KW: {
        enterOuterAlt(_localctx, 6);
        setState(592);
        match(TestFlowDSLParser::NULL_KW);
        break;
      }

      case TestFlowDSLParser::PARAM_REF: {
        enterOuterAlt(_localctx, 7);
        setState(593);
        match(TestFlowDSLParser::PARAM_REF);
        break;
      }

      case TestFlowDSLParser::DURATION_MS: {
        enterOuterAlt(_localctx, 8);
        setState(594);
        match(TestFlowDSLParser::DURATION_MS);
        break;
      }

      case TestFlowDSLParser::PARAM_DURATION_MS: {
        enterOuterAlt(_localctx, 9);
        setState(595);
        match(TestFlowDSLParser::PARAM_DURATION_MS);
        break;
      }

      case TestFlowDSLParser::RESOURCE_PATH: {
        enterOuterAlt(_localctx, 10);
        setState(596);
        match(TestFlowDSLParser::RESOURCE_PATH);
        break;
      }

      case TestFlowDSLParser::LBRACE: {
        enterOuterAlt(_localctx, 11);
        setState(597);
        jsonObject();
        break;
      }

      case TestFlowDSLParser::LBRACKET: {
        enterOuterAlt(_localctx, 12);
        setState(598);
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
  enterRule(_localctx, 88, TestFlowDSLParser::RuleJsonArray);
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
    setState(601);
    match(TestFlowDSLParser::LBRACKET);
    setState(613);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (((((_la - 43) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 43)) & ((1ULL << (TestFlowDSLParser::TRUE_KW - 43))
      | (1ULL << (TestFlowDSLParser::FALSE_KW - 43))
      | (1ULL << (TestFlowDSLParser::NULL_KW - 43))
      | (1ULL << (TestFlowDSLParser::LBRACE - 43))
      | (1ULL << (TestFlowDSLParser::LBRACKET - 43))
      | (1ULL << (TestFlowDSLParser::RESOURCE_PATH - 43))
      | (1ULL << (TestFlowDSLParser::PARAM_DURATION_MS - 43))
      | (1ULL << (TestFlowDSLParser::PARAM_REF - 43))
      | (1ULL << (TestFlowDSLParser::DURATION_MS - 43))
      | (1ULL << (TestFlowDSLParser::FLOAT - 43))
      | (1ULL << (TestFlowDSLParser::INTEGER - 43))
      | (1ULL << (TestFlowDSLParser::STRING - 43)))) != 0)) {
      setState(602);
      jsonValue();
      setState(607);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 83, _ctx);
      while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
        if (alt == 1) {
          setState(603);
          match(TestFlowDSLParser::COMMA);
          setState(604);
          jsonValue(); 
        }
        setState(609);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 83, _ctx);
      }
      setState(611);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COMMA) {
        setState(610);
        match(TestFlowDSLParser::COMMA);
      }
    }
    setState(615);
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

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::DURATION_MS() {
  return getToken(TestFlowDSLParser::DURATION_MS, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::PARAM_DURATION_MS() {
  return getToken(TestFlowDSLParser::PARAM_DURATION_MS, 0);
}

tree::TerminalNode* TestFlowDSLParser::LiteralValueContext::RESOURCE_PATH() {
  return getToken(TestFlowDSLParser::RESOURCE_PATH, 0);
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
  enterRule(_localctx, 90, TestFlowDSLParser::RuleLiteralValue);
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
    setState(617);
    _la = _input->LA(1);
    if (!(((((_la - 43) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 43)) & ((1ULL << (TestFlowDSLParser::TRUE_KW - 43))
      | (1ULL << (TestFlowDSLParser::FALSE_KW - 43))
      | (1ULL << (TestFlowDSLParser::NULL_KW - 43))
      | (1ULL << (TestFlowDSLParser::RESOURCE_PATH - 43))
      | (1ULL << (TestFlowDSLParser::PARAM_DURATION_MS - 43))
      | (1ULL << (TestFlowDSLParser::PARAM_REF - 43))
      | (1ULL << (TestFlowDSLParser::DURATION_MS - 43))
      | (1ULL << (TestFlowDSLParser::FLOAT - 43))
      | (1ULL << (TestFlowDSLParser::INTEGER - 43))
      | (1ULL << (TestFlowDSLParser::STRING - 43))
      | (1ULL << (TestFlowDSLParser::IDENT - 43)))) != 0))) {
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
