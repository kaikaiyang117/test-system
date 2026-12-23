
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
      "sampleDecl", "eventWatcherDecl", "stageItem", "timeWindowClause", 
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
      "", "'\\u8BEF\\u5DEE<='", "'true'", "'false'", "'null'", "'->'", "'&&'", 
      "'||'", "'=='", "'!='", "'>='", "'<='", "'='", "'>'", "'<'", "'{'", 
      "'}'", "'['", "']'", "'('", "')'", "','", "':'", "';'"
    },
    std::vector<std::string>{
      "", "CASE_KW", "PARAM_KW", "STAGE_KW", "STAGE_SETUP", "STAGE_EXEC", 
      "STAGE_CLEANUP", "SAMPLE_KW", "PERIOD_KW", "STEP_KW", "CALL_KW", "FAULT_KW", 
      "WAIT_UNTIL_KW", "WAIT_KW", "TIMEOUT_KW", "DRMS_RAW_STMT", "DRMS_KW", 
      "ASSERT_KW", "WITHIN_KW", "HOLD_KW", "OBSERVE_KW", "WINDOW_KW", "AFTER_KW", 
      "WHEN_KW", "DELAY_KW", "PARALLEL_KW", "IF_KW", "ELSE_KW", "CONTAINS_KW", 
      "ERR_LE_KW", "TRUE_KW", "FALSE_KW", "NULL_KW", "ARROW", "AND", "OR", 
      "EQEQ", "NEQ", "GTE", "LTE", "EQ", "GT", "LT", "LBRACE", "RBRACE", 
      "LBRACKET", "RBRACKET", "LPAREN", "RPAREN", "COMMA", "COLON", "SEMI", 
      "RESOURCE_PATH", "PARAM_DURATION_MS", "PARAM_REF", "DURATION_MS", 
      "FLOAT", "INTEGER", "STRING", "IDENT", "WS", "HASH_COMMENT", "SLASH_COMMENT", 
      "DASH_COMMENT", "BLOCK_COMMENT"
    }
  );
  static const int32_t serializedATNSegment[] = {
  	4,1,64,482,2,0,7,0,2,1,7,1,2,2,7,2,2,3,7,3,2,4,7,4,2,5,7,5,2,6,7,6,2,
  	7,7,7,2,8,7,8,2,9,7,9,2,10,7,10,2,11,7,11,2,12,7,12,2,13,7,13,2,14,7,
  	14,2,15,7,15,2,16,7,16,2,17,7,17,2,18,7,18,2,19,7,19,2,20,7,20,2,21,7,
  	21,2,22,7,22,2,23,7,23,2,24,7,24,2,25,7,25,2,26,7,26,2,27,7,27,2,28,7,
  	28,2,29,7,29,2,30,7,30,2,31,7,31,2,32,7,32,2,33,7,33,2,34,7,34,2,35,7,
  	35,2,36,7,36,2,37,7,37,2,38,7,38,2,39,7,39,2,40,7,40,2,41,7,41,1,0,3,
  	0,86,8,0,1,0,5,0,89,8,0,10,0,12,0,92,9,0,1,0,5,0,95,8,0,10,0,12,0,98,
  	9,0,1,0,1,0,1,1,1,1,1,1,3,1,105,8,1,1,2,1,2,1,2,1,2,1,2,3,2,112,8,2,1,
  	3,1,3,1,3,1,3,5,3,118,8,3,10,3,12,3,121,9,3,1,3,1,3,1,3,1,3,1,3,3,3,128,
  	8,3,1,3,5,3,131,8,3,10,3,12,3,134,9,3,3,3,136,8,3,1,4,1,4,1,5,1,5,1,5,
  	3,5,143,8,5,1,6,1,6,1,6,1,6,1,6,1,6,1,6,3,6,152,8,6,1,6,5,6,155,8,6,10,
  	6,12,6,158,9,6,1,6,1,6,1,6,1,6,1,6,1,6,1,6,3,6,167,8,6,1,6,4,6,170,8,
  	6,11,6,12,6,171,3,6,174,8,6,1,7,1,7,3,7,178,8,7,1,7,1,7,1,7,1,7,1,7,3,
  	7,185,8,7,1,7,1,7,3,7,189,8,7,1,7,1,7,3,7,193,8,7,1,7,1,7,5,7,197,8,7,
  	10,7,12,7,200,9,7,1,7,3,7,203,8,7,1,8,1,8,1,8,3,8,208,8,8,1,9,1,9,1,9,
  	1,9,1,9,1,9,1,9,1,9,3,9,218,8,9,1,10,1,10,1,10,1,10,3,10,224,8,10,1,10,
  	1,10,3,10,228,8,10,1,11,1,11,3,11,232,8,11,1,11,1,11,3,11,236,8,11,1,
  	12,1,12,1,12,3,12,241,8,12,1,12,1,12,5,12,245,8,12,10,12,12,12,248,9,
  	12,1,12,1,12,1,12,1,12,1,12,3,12,255,8,12,1,12,3,12,258,8,12,1,12,4,12,
  	261,8,12,11,12,12,12,262,3,12,265,8,12,1,13,1,13,3,13,269,8,13,1,14,1,
  	14,3,14,273,8,14,1,14,1,14,1,14,1,14,1,14,5,14,280,8,14,10,14,12,14,283,
  	9,14,1,14,1,14,3,14,287,8,14,1,15,1,15,1,15,5,15,292,8,15,10,15,12,15,
  	295,9,15,1,15,1,15,1,15,3,15,300,8,15,1,16,1,16,1,16,1,16,1,16,1,16,3,
  	16,308,8,16,1,17,1,17,1,17,3,17,313,8,17,1,17,3,17,316,8,17,1,18,1,18,
  	1,18,3,18,321,8,18,1,18,3,18,324,8,18,1,19,1,19,1,19,3,19,329,8,19,1,
  	20,1,20,1,20,1,20,1,20,1,20,1,20,3,20,338,8,20,1,21,1,21,1,21,3,21,343,
  	8,21,1,21,3,21,346,8,21,1,22,1,22,1,22,3,22,351,8,22,1,22,3,22,354,8,
  	22,1,22,3,22,357,8,22,1,23,1,23,1,23,1,23,3,23,363,8,23,1,24,1,24,1,24,
  	1,25,1,25,1,25,1,25,1,25,1,25,3,25,374,8,25,1,25,1,25,1,25,1,25,1,25,
  	1,25,5,25,382,8,25,10,25,12,25,385,9,25,1,26,1,26,1,26,1,26,1,26,1,26,
  	1,26,1,26,1,26,1,26,3,26,397,8,26,1,27,1,27,1,28,1,28,1,28,1,28,5,28,
  	405,8,28,10,28,12,28,408,9,28,1,28,1,28,1,29,1,29,1,29,1,29,1,30,1,30,
  	1,31,1,31,1,32,1,32,1,33,1,33,1,34,1,34,1,35,1,35,1,36,1,36,1,36,1,36,
  	5,36,432,8,36,10,36,12,36,435,9,36,1,36,3,36,438,8,36,3,36,440,8,36,1,
  	36,1,36,1,37,1,37,1,37,1,37,1,38,1,38,1,39,1,39,1,39,1,39,1,39,1,39,1,
  	39,1,39,1,39,1,39,1,39,1,39,3,39,462,8,39,1,40,1,40,1,40,1,40,5,40,468,
  	8,40,10,40,12,40,471,9,40,1,40,3,40,474,8,40,3,40,476,8,40,1,40,1,40,
  	1,41,1,41,1,41,0,1,50,42,0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30,32,
  	34,36,38,40,42,44,46,48,50,52,54,56,58,60,62,64,66,68,70,72,74,76,78,
  	80,82,0,9,1,0,4,6,2,0,28,28,36,42,2,0,54,54,58,59,2,0,57,57,59,59,3,0,
  	52,52,54,54,58,58,2,0,53,55,57,57,2,0,54,54,56,57,7,0,1,3,7,9,14,14,20,
  	22,24,24,28,28,58,59,2,0,30,32,52,59,519,0,85,1,0,0,0,2,101,1,0,0,0,4,
  	106,1,0,0,0,6,135,1,0,0,0,8,137,1,0,0,0,10,142,1,0,0,0,12,173,1,0,0,0,
  	14,175,1,0,0,0,16,207,1,0,0,0,18,209,1,0,0,0,20,219,1,0,0,0,22,229,1,
  	0,0,0,24,264,1,0,0,0,26,268,1,0,0,0,28,270,1,0,0,0,30,299,1,0,0,0,32,
  	307,1,0,0,0,34,309,1,0,0,0,36,317,1,0,0,0,38,325,1,0,0,0,40,330,1,0,0,
  	0,42,345,1,0,0,0,44,347,1,0,0,0,46,362,1,0,0,0,48,364,1,0,0,0,50,373,
  	1,0,0,0,52,396,1,0,0,0,54,398,1,0,0,0,56,400,1,0,0,0,58,411,1,0,0,0,60,
  	415,1,0,0,0,62,417,1,0,0,0,64,419,1,0,0,0,66,421,1,0,0,0,68,423,1,0,0,
  	0,70,425,1,0,0,0,72,427,1,0,0,0,74,443,1,0,0,0,76,447,1,0,0,0,78,461,
  	1,0,0,0,80,463,1,0,0,0,82,479,1,0,0,0,84,86,3,2,1,0,85,84,1,0,0,0,85,
  	86,1,0,0,0,86,90,1,0,0,0,87,89,3,4,2,0,88,87,1,0,0,0,89,92,1,0,0,0,90,
  	88,1,0,0,0,90,91,1,0,0,0,91,96,1,0,0,0,92,90,1,0,0,0,93,95,3,6,3,0,94,
  	93,1,0,0,0,95,98,1,0,0,0,96,94,1,0,0,0,96,97,1,0,0,0,97,99,1,0,0,0,98,
  	96,1,0,0,0,99,100,5,0,0,1,100,1,1,0,0,0,101,102,5,1,0,0,102,104,3,70,
  	35,0,103,105,5,51,0,0,104,103,1,0,0,0,104,105,1,0,0,0,105,3,1,0,0,0,106,
  	107,5,2,0,0,107,108,5,59,0,0,108,109,5,40,0,0,109,111,3,82,41,0,110,112,
  	5,51,0,0,111,110,1,0,0,0,111,112,1,0,0,0,112,5,1,0,0,0,113,114,5,3,0,
  	0,114,115,3,8,4,0,115,119,5,43,0,0,116,118,3,10,5,0,117,116,1,0,0,0,118,
  	121,1,0,0,0,119,117,1,0,0,0,119,120,1,0,0,0,120,122,1,0,0,0,121,119,1,
  	0,0,0,122,123,5,44,0,0,123,136,1,0,0,0,124,125,5,3,0,0,125,127,3,8,4,
  	0,126,128,5,50,0,0,127,126,1,0,0,0,127,128,1,0,0,0,128,132,1,0,0,0,129,
  	131,3,10,5,0,130,129,1,0,0,0,131,134,1,0,0,0,132,130,1,0,0,0,132,133,
  	1,0,0,0,133,136,1,0,0,0,134,132,1,0,0,0,135,113,1,0,0,0,135,124,1,0,0,
  	0,136,7,1,0,0,0,137,138,7,0,0,0,138,9,1,0,0,0,139,143,3,12,6,0,140,143,
  	3,14,7,0,141,143,3,16,8,0,142,139,1,0,0,0,142,140,1,0,0,0,142,141,1,0,
  	0,0,143,11,1,0,0,0,144,145,5,7,0,0,145,146,3,56,28,0,146,147,5,8,0,0,
  	147,148,3,66,33,0,148,149,5,43,0,0,149,156,5,52,0,0,150,152,5,49,0,0,
  	151,150,1,0,0,0,151,152,1,0,0,0,152,153,1,0,0,0,153,155,5,52,0,0,154,
  	151,1,0,0,0,155,158,1,0,0,0,156,154,1,0,0,0,156,157,1,0,0,0,157,159,1,
  	0,0,0,158,156,1,0,0,0,159,160,5,44,0,0,160,174,1,0,0,0,161,162,5,7,0,
  	0,162,163,3,56,28,0,163,164,5,8,0,0,164,166,3,66,33,0,165,167,5,50,0,
  	0,166,165,1,0,0,0,166,167,1,0,0,0,167,169,1,0,0,0,168,170,5,52,0,0,169,
  	168,1,0,0,0,170,171,1,0,0,0,171,169,1,0,0,0,171,172,1,0,0,0,172,174,1,
  	0,0,0,173,144,1,0,0,0,173,161,1,0,0,0,174,13,1,0,0,0,175,177,5,23,0,0,
  	176,178,3,62,31,0,177,176,1,0,0,0,177,178,1,0,0,0,178,179,1,0,0,0,179,
  	180,5,47,0,0,180,181,3,50,25,0,181,184,5,48,0,0,182,183,5,24,0,0,183,
  	185,3,66,33,0,184,182,1,0,0,0,184,185,1,0,0,0,185,202,1,0,0,0,186,188,
  	5,33,0,0,187,189,3,58,29,0,188,187,1,0,0,0,188,189,1,0,0,0,189,190,1,
  	0,0,0,190,192,3,32,16,0,191,193,5,51,0,0,192,191,1,0,0,0,192,193,1,0,
  	0,0,193,203,1,0,0,0,194,198,5,43,0,0,195,197,3,16,8,0,196,195,1,0,0,0,
  	197,200,1,0,0,0,198,196,1,0,0,0,198,199,1,0,0,0,199,201,1,0,0,0,200,198,
  	1,0,0,0,201,203,5,44,0,0,202,186,1,0,0,0,202,194,1,0,0,0,203,15,1,0,0,
  	0,204,208,3,20,10,0,205,208,3,24,12,0,206,208,3,28,14,0,207,204,1,0,0,
  	0,207,205,1,0,0,0,207,206,1,0,0,0,208,17,1,0,0,0,209,210,5,21,0,0,210,
  	211,5,45,0,0,211,212,3,66,33,0,212,213,5,49,0,0,213,214,3,66,33,0,214,
  	217,5,46,0,0,215,216,5,22,0,0,216,218,3,62,31,0,217,215,1,0,0,0,217,218,
  	1,0,0,0,218,19,1,0,0,0,219,220,5,9,0,0,220,221,3,62,31,0,221,223,3,58,
  	29,0,222,224,3,18,9,0,223,222,1,0,0,0,223,224,1,0,0,0,224,225,1,0,0,0,
  	225,227,3,32,16,0,226,228,5,51,0,0,227,226,1,0,0,0,227,228,1,0,0,0,228,
  	21,1,0,0,0,229,231,3,58,29,0,230,232,3,18,9,0,231,230,1,0,0,0,231,232,
  	1,0,0,0,232,233,1,0,0,0,233,235,3,32,16,0,234,236,5,51,0,0,235,234,1,
  	0,0,0,235,236,1,0,0,0,236,23,1,0,0,0,237,238,5,25,0,0,238,240,3,62,31,
  	0,239,241,5,58,0,0,240,239,1,0,0,0,240,241,1,0,0,0,241,242,1,0,0,0,242,
  	246,5,43,0,0,243,245,3,26,13,0,244,243,1,0,0,0,245,248,1,0,0,0,246,244,
  	1,0,0,0,246,247,1,0,0,0,247,249,1,0,0,0,248,246,1,0,0,0,249,250,5,44,
  	0,0,250,265,1,0,0,0,251,252,5,25,0,0,252,254,3,62,31,0,253,255,5,58,0,
  	0,254,253,1,0,0,0,254,255,1,0,0,0,255,257,1,0,0,0,256,258,5,50,0,0,257,
  	256,1,0,0,0,257,258,1,0,0,0,258,260,1,0,0,0,259,261,3,22,11,0,260,259,
  	1,0,0,0,261,262,1,0,0,0,262,260,1,0,0,0,262,263,1,0,0,0,263,265,1,0,0,
  	0,264,237,1,0,0,0,264,251,1,0,0,0,265,25,1,0,0,0,266,269,3,20,10,0,267,
  	269,3,22,11,0,268,266,1,0,0,0,268,267,1,0,0,0,269,27,1,0,0,0,270,272,
  	5,26,0,0,271,273,3,62,31,0,272,271,1,0,0,0,272,273,1,0,0,0,273,274,1,
  	0,0,0,274,275,5,47,0,0,275,276,3,50,25,0,276,277,5,48,0,0,277,281,5,43,
  	0,0,278,280,3,16,8,0,279,278,1,0,0,0,280,283,1,0,0,0,281,279,1,0,0,0,
  	281,282,1,0,0,0,282,284,1,0,0,0,283,281,1,0,0,0,284,286,5,44,0,0,285,
  	287,3,30,15,0,286,285,1,0,0,0,286,287,1,0,0,0,287,29,1,0,0,0,288,289,
  	5,27,0,0,289,293,5,43,0,0,290,292,3,16,8,0,291,290,1,0,0,0,292,295,1,
  	0,0,0,293,291,1,0,0,0,293,294,1,0,0,0,294,296,1,0,0,0,295,293,1,0,0,0,
  	296,300,5,44,0,0,297,298,5,27,0,0,298,300,3,28,14,0,299,288,1,0,0,0,299,
  	297,1,0,0,0,300,31,1,0,0,0,301,308,3,34,17,0,302,308,3,36,18,0,303,308,
  	3,38,19,0,304,308,3,40,20,0,305,308,3,42,21,0,306,308,3,44,22,0,307,301,
  	1,0,0,0,307,302,1,0,0,0,307,303,1,0,0,0,307,304,1,0,0,0,307,305,1,0,0,
  	0,307,306,1,0,0,0,308,33,1,0,0,0,309,310,5,10,0,0,310,312,3,64,32,0,311,
  	313,3,72,36,0,312,311,1,0,0,0,312,313,1,0,0,0,313,315,1,0,0,0,314,316,
  	5,58,0,0,315,314,1,0,0,0,315,316,1,0,0,0,316,35,1,0,0,0,317,318,5,11,
  	0,0,318,320,3,64,32,0,319,321,3,72,36,0,320,319,1,0,0,0,320,321,1,0,0,
  	0,321,323,1,0,0,0,322,324,5,58,0,0,323,322,1,0,0,0,323,324,1,0,0,0,324,
  	37,1,0,0,0,325,326,5,13,0,0,326,328,3,66,33,0,327,329,5,58,0,0,328,327,
  	1,0,0,0,328,329,1,0,0,0,329,39,1,0,0,0,330,331,5,12,0,0,331,332,3,64,
  	32,0,332,333,3,54,27,0,333,334,3,82,41,0,334,335,5,14,0,0,335,337,3,66,
  	33,0,336,338,5,58,0,0,337,336,1,0,0,0,337,338,1,0,0,0,338,41,1,0,0,0,
  	339,346,5,15,0,0,340,342,5,16,0,0,341,343,5,50,0,0,342,341,1,0,0,0,342,
  	343,1,0,0,0,343,344,1,0,0,0,344,346,5,58,0,0,345,339,1,0,0,0,345,340,
  	1,0,0,0,346,43,1,0,0,0,347,348,5,17,0,0,348,350,3,50,25,0,349,351,3,46,
  	23,0,350,349,1,0,0,0,350,351,1,0,0,0,351,353,1,0,0,0,352,354,3,48,24,
  	0,353,352,1,0,0,0,353,354,1,0,0,0,354,356,1,0,0,0,355,357,5,58,0,0,356,
  	355,1,0,0,0,356,357,1,0,0,0,357,45,1,0,0,0,358,359,5,18,0,0,359,363,3,
  	66,33,0,360,361,5,19,0,0,361,363,3,66,33,0,362,358,1,0,0,0,362,360,1,
  	0,0,0,363,47,1,0,0,0,364,365,5,20,0,0,365,366,3,66,33,0,366,49,1,0,0,
  	0,367,368,6,25,-1,0,368,369,5,47,0,0,369,370,3,50,25,0,370,371,5,48,0,
  	0,371,374,1,0,0,0,372,374,3,52,26,0,373,367,1,0,0,0,373,372,1,0,0,0,374,
  	383,1,0,0,0,375,376,10,4,0,0,376,377,5,34,0,0,377,382,3,50,25,5,378,379,
  	10,3,0,0,379,380,5,35,0,0,380,382,3,50,25,4,381,375,1,0,0,0,381,378,1,
  	0,0,0,382,385,1,0,0,0,383,381,1,0,0,0,383,384,1,0,0,0,384,51,1,0,0,0,
  	385,383,1,0,0,0,386,387,3,64,32,0,387,388,5,29,0,0,388,389,3,64,32,0,
  	389,390,5,50,0,0,390,391,3,68,34,0,391,397,1,0,0,0,392,393,3,64,32,0,
  	393,394,3,54,27,0,394,395,3,82,41,0,395,397,1,0,0,0,396,386,1,0,0,0,396,
  	392,1,0,0,0,397,53,1,0,0,0,398,399,7,1,0,0,399,55,1,0,0,0,400,401,5,45,
  	0,0,401,406,3,60,30,0,402,403,5,49,0,0,403,405,3,60,30,0,404,402,1,0,
  	0,0,405,408,1,0,0,0,406,404,1,0,0,0,406,407,1,0,0,0,407,409,1,0,0,0,408,
  	406,1,0,0,0,409,410,5,46,0,0,410,57,1,0,0,0,411,412,5,45,0,0,412,413,
  	3,60,30,0,413,414,5,46,0,0,414,59,1,0,0,0,415,416,7,2,0,0,416,61,1,0,
  	0,0,417,418,7,3,0,0,418,63,1,0,0,0,419,420,7,4,0,0,420,65,1,0,0,0,421,
  	422,7,5,0,0,422,67,1,0,0,0,423,424,7,6,0,0,424,69,1,0,0,0,425,426,7,2,
  	0,0,426,71,1,0,0,0,427,439,5,43,0,0,428,433,3,74,37,0,429,430,5,49,0,
  	0,430,432,3,74,37,0,431,429,1,0,0,0,432,435,1,0,0,0,433,431,1,0,0,0,433,
  	434,1,0,0,0,434,437,1,0,0,0,435,433,1,0,0,0,436,438,5,49,0,0,437,436,
  	1,0,0,0,437,438,1,0,0,0,438,440,1,0,0,0,439,428,1,0,0,0,439,440,1,0,0,
  	0,440,441,1,0,0,0,441,442,5,44,0,0,442,73,1,0,0,0,443,444,3,76,38,0,444,
  	445,5,50,0,0,445,446,3,78,39,0,446,75,1,0,0,0,447,448,7,7,0,0,448,77,
  	1,0,0,0,449,462,5,58,0,0,450,462,5,56,0,0,451,462,5,57,0,0,452,462,5,
  	30,0,0,453,462,5,31,0,0,454,462,5,32,0,0,455,462,5,54,0,0,456,462,5,55,
  	0,0,457,462,5,53,0,0,458,462,5,52,0,0,459,462,3,72,36,0,460,462,3,80,
  	40,0,461,449,1,0,0,0,461,450,1,0,0,0,461,451,1,0,0,0,461,452,1,0,0,0,
  	461,453,1,0,0,0,461,454,1,0,0,0,461,455,1,0,0,0,461,456,1,0,0,0,461,457,
  	1,0,0,0,461,458,1,0,0,0,461,459,1,0,0,0,461,460,1,0,0,0,462,79,1,0,0,
  	0,463,475,5,45,0,0,464,469,3,78,39,0,465,466,5,49,0,0,466,468,3,78,39,
  	0,467,465,1,0,0,0,468,471,1,0,0,0,469,467,1,0,0,0,469,470,1,0,0,0,470,
  	473,1,0,0,0,471,469,1,0,0,0,472,474,5,49,0,0,473,472,1,0,0,0,473,474,
  	1,0,0,0,474,476,1,0,0,0,475,464,1,0,0,0,475,476,1,0,0,0,476,477,1,0,0,
  	0,477,478,5,46,0,0,478,81,1,0,0,0,479,480,7,8,0,0,480,83,1,0,0,0,64,85,
  	90,96,104,111,119,127,132,135,142,151,156,166,171,173,177,184,188,192,
  	198,202,207,217,223,227,231,235,240,246,254,257,262,264,268,272,281,286,
  	293,299,307,312,315,320,323,328,337,342,345,350,353,356,362,373,381,383,
  	396,406,433,437,439,461,469,473,475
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
    setState(85);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::CASE_KW) {
      setState(84);
      caseHeader();
    }
    setState(90);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == TestFlowDSLParser::PARAM_KW) {
      setState(87);
      paramDecl();
      setState(92);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(96);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == TestFlowDSLParser::STAGE_KW) {
      setState(93);
      stageBlock();
      setState(98);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(99);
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
    setState(101);
    match(TestFlowDSLParser::CASE_KW);
    setState(102);
    textValue();
    setState(104);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(103);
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
    setState(106);
    match(TestFlowDSLParser::PARAM_KW);
    setState(107);
    match(TestFlowDSLParser::IDENT);
    setState(108);
    match(TestFlowDSLParser::EQ);
    setState(109);
    literalValue();
    setState(111);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(110);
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
    setState(135);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 8, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(113);
      match(TestFlowDSLParser::STAGE_KW);
      setState(114);
      stageName();
      setState(115);
      match(TestFlowDSLParser::LBRACE);
      setState(119);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::SAMPLE_KW)
        | (1ULL << TestFlowDSLParser::STEP_KW)
        | (1ULL << TestFlowDSLParser::WHEN_KW)
        | (1ULL << TestFlowDSLParser::PARALLEL_KW)
        | (1ULL << TestFlowDSLParser::IF_KW))) != 0)) {
        setState(116);
        stageElement();
        setState(121);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(122);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(124);
      match(TestFlowDSLParser::STAGE_KW);
      setState(125);
      stageName();
      setState(127);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COLON) {
        setState(126);
        match(TestFlowDSLParser::COLON);
      }
      setState(132);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::SAMPLE_KW)
        | (1ULL << TestFlowDSLParser::STEP_KW)
        | (1ULL << TestFlowDSLParser::WHEN_KW)
        | (1ULL << TestFlowDSLParser::PARALLEL_KW)
        | (1ULL << TestFlowDSLParser::IF_KW))) != 0)) {
        setState(129);
        stageElement();
        setState(134);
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
    setState(137);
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
    setState(142);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::SAMPLE_KW: {
        enterOuterAlt(_localctx, 1);
        setState(139);
        sampleDecl();
        break;
      }

      case TestFlowDSLParser::WHEN_KW: {
        enterOuterAlt(_localctx, 2);
        setState(140);
        eventWatcherDecl();
        break;
      }

      case TestFlowDSLParser::STEP_KW:
      case TestFlowDSLParser::PARALLEL_KW:
      case TestFlowDSLParser::IF_KW: {
        enterOuterAlt(_localctx, 3);
        setState(141);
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
    setState(173);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 14, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(144);
      match(TestFlowDSLParser::SAMPLE_KW);
      setState(145);
      nodeList();
      setState(146);
      match(TestFlowDSLParser::PERIOD_KW);
      setState(147);
      durationVal();
      setState(148);
      match(TestFlowDSLParser::LBRACE);
      setState(149);
      match(TestFlowDSLParser::RESOURCE_PATH);
      setState(156);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == TestFlowDSLParser::COMMA

      || _la == TestFlowDSLParser::RESOURCE_PATH) {
        setState(151);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COMMA) {
          setState(150);
          match(TestFlowDSLParser::COMMA);
        }
        setState(153);
        match(TestFlowDSLParser::RESOURCE_PATH);
        setState(158);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(159);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(161);
      match(TestFlowDSLParser::SAMPLE_KW);
      setState(162);
      nodeList();
      setState(163);
      match(TestFlowDSLParser::PERIOD_KW);
      setState(164);
      durationVal();
      setState(166);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COLON) {
        setState(165);
        match(TestFlowDSLParser::COLON);
      }
      setState(169); 
      _errHandler->sync(this);
      _la = _input->LA(1);
      do {
        setState(168);
        match(TestFlowDSLParser::RESOURCE_PATH);
        setState(171); 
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
  enterRule(_localctx, 14, TestFlowDSLParser::RuleEventWatcherDecl);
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
    match(TestFlowDSLParser::WHEN_KW);
    setState(177);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::INTEGER

    || _la == TestFlowDSLParser::IDENT) {
      setState(176);
      stepId();
    }
    setState(179);
    match(TestFlowDSLParser::LPAREN);
    setState(180);
    conditionExpr(0);
    setState(181);
    match(TestFlowDSLParser::RPAREN);
    setState(184);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::DELAY_KW) {
      setState(182);
      match(TestFlowDSLParser::DELAY_KW);
      setState(183);
      durationVal();
    }
    setState(202);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::ARROW: {
        setState(186);
        match(TestFlowDSLParser::ARROW);
        setState(188);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::LBRACKET) {
          setState(187);
          bracketTarget();
        }
        setState(190);
        actionBody();
        setState(192);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::SEMI) {
          setState(191);
          match(TestFlowDSLParser::SEMI);
        }
        break;
      }

      case TestFlowDSLParser::LBRACE: {
        setState(194);
        match(TestFlowDSLParser::LBRACE);
        setState(198);
        _errHandler->sync(this);
        _la = _input->LA(1);
        while ((((_la & ~ 0x3fULL) == 0) &&
          ((1ULL << _la) & ((1ULL << TestFlowDSLParser::STEP_KW)
          | (1ULL << TestFlowDSLParser::PARALLEL_KW)
          | (1ULL << TestFlowDSLParser::IF_KW))) != 0)) {
          setState(195);
          stageItem();
          setState(200);
          _errHandler->sync(this);
          _la = _input->LA(1);
        }
        setState(201);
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
  enterRule(_localctx, 16, TestFlowDSLParser::RuleStageItem);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(207);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STEP_KW: {
        enterOuterAlt(_localctx, 1);
        setState(204);
        stepStmt();
        break;
      }

      case TestFlowDSLParser::PARALLEL_KW: {
        enterOuterAlt(_localctx, 2);
        setState(205);
        parallelBlock();
        break;
      }

      case TestFlowDSLParser::IF_KW: {
        enterOuterAlt(_localctx, 3);
        setState(206);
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
  enterRule(_localctx, 18, TestFlowDSLParser::RuleTimeWindowClause);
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
    setState(209);
    match(TestFlowDSLParser::WINDOW_KW);
    setState(210);
    match(TestFlowDSLParser::LBRACKET);
    setState(211);
    durationVal();
    setState(212);
    match(TestFlowDSLParser::COMMA);
    setState(213);
    durationVal();
    setState(214);
    match(TestFlowDSLParser::RBRACKET);
    setState(217);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::AFTER_KW) {
      setState(215);
      match(TestFlowDSLParser::AFTER_KW);
      setState(216);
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

TestFlowDSLParser::TimeWindowClauseContext* TestFlowDSLParser::StepStmtContext::timeWindowClause() {
  return getRuleContext<TestFlowDSLParser::TimeWindowClauseContext>(0);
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
  enterRule(_localctx, 20, TestFlowDSLParser::RuleStepStmt);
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
    setState(219);
    match(TestFlowDSLParser::STEP_KW);
    setState(220);
    stepId();
    setState(221);
    bracketTarget();
    setState(223);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::WINDOW_KW) {
      setState(222);
      timeWindowClause();
    }
    setState(225);
    actionBody();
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

TestFlowDSLParser::TimeWindowClauseContext* TestFlowDSLParser::LegacyBranchStmtContext::timeWindowClause() {
  return getRuleContext<TestFlowDSLParser::TimeWindowClauseContext>(0);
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
  enterRule(_localctx, 22, TestFlowDSLParser::RuleLegacyBranchStmt);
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
    setState(229);
    bracketTarget();
    setState(231);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::WINDOW_KW) {
      setState(230);
      timeWindowClause();
    }
    setState(233);
    actionBody();
    setState(235);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(234);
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
  enterRule(_localctx, 24, TestFlowDSLParser::RuleParallelBlock);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(264);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 32, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(237);
      match(TestFlowDSLParser::PARALLEL_KW);
      setState(238);
      stepId();
      setState(240);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::STRING) {
        setState(239);
        match(TestFlowDSLParser::STRING);
      }
      setState(242);
      match(TestFlowDSLParser::LBRACE);
      setState(246);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == TestFlowDSLParser::STEP_KW

      || _la == TestFlowDSLParser::LBRACKET) {
        setState(243);
        parallelItem();
        setState(248);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(249);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(251);
      match(TestFlowDSLParser::PARALLEL_KW);
      setState(252);
      stepId();
      setState(254);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::STRING) {
        setState(253);
        match(TestFlowDSLParser::STRING);
      }
      setState(257);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COLON) {
        setState(256);
        match(TestFlowDSLParser::COLON);
      }
      setState(260); 
      _errHandler->sync(this);
      _la = _input->LA(1);
      do {
        setState(259);
        legacyBranchStmt();
        setState(262); 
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
  enterRule(_localctx, 26, TestFlowDSLParser::RuleParallelItem);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(268);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STEP_KW: {
        enterOuterAlt(_localctx, 1);
        setState(266);
        stepStmt();
        break;
      }

      case TestFlowDSLParser::LBRACKET: {
        enterOuterAlt(_localctx, 2);
        setState(267);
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
  enterRule(_localctx, 28, TestFlowDSLParser::RuleIfBlock);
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
    setState(270);
    match(TestFlowDSLParser::IF_KW);
    setState(272);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::INTEGER

    || _la == TestFlowDSLParser::IDENT) {
      setState(271);
      stepId();
    }
    setState(274);
    match(TestFlowDSLParser::LPAREN);
    setState(275);
    conditionExpr(0);
    setState(276);
    match(TestFlowDSLParser::RPAREN);
    setState(277);
    match(TestFlowDSLParser::LBRACE);
    setState(281);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::STEP_KW)
      | (1ULL << TestFlowDSLParser::PARALLEL_KW)
      | (1ULL << TestFlowDSLParser::IF_KW))) != 0)) {
      setState(278);
      stageItem();
      setState(283);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(284);
    match(TestFlowDSLParser::RBRACE);
    setState(286);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::ELSE_KW) {
      setState(285);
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
  enterRule(_localctx, 30, TestFlowDSLParser::RuleElseClause);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(299);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 38, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(288);
      match(TestFlowDSLParser::ELSE_KW);
      setState(289);
      match(TestFlowDSLParser::LBRACE);
      setState(293);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::STEP_KW)
        | (1ULL << TestFlowDSLParser::PARALLEL_KW)
        | (1ULL << TestFlowDSLParser::IF_KW))) != 0)) {
        setState(290);
        stageItem();
        setState(295);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(296);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(297);
      match(TestFlowDSLParser::ELSE_KW);
      setState(298);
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
  enterRule(_localctx, 32, TestFlowDSLParser::RuleActionBody);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(307);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::CALL_KW: {
        enterOuterAlt(_localctx, 1);
        setState(301);
        callAction();
        break;
      }

      case TestFlowDSLParser::FAULT_KW: {
        enterOuterAlt(_localctx, 2);
        setState(302);
        faultAction();
        break;
      }

      case TestFlowDSLParser::WAIT_KW: {
        enterOuterAlt(_localctx, 3);
        setState(303);
        waitAction();
        break;
      }

      case TestFlowDSLParser::WAIT_UNTIL_KW: {
        enterOuterAlt(_localctx, 4);
        setState(304);
        waitUntilAction();
        break;
      }

      case TestFlowDSLParser::DRMS_RAW_STMT:
      case TestFlowDSLParser::DRMS_KW: {
        enterOuterAlt(_localctx, 5);
        setState(305);
        drmsAction();
        break;
      }

      case TestFlowDSLParser::ASSERT_KW: {
        enterOuterAlt(_localctx, 6);
        setState(306);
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
  enterRule(_localctx, 34, TestFlowDSLParser::RuleCallAction);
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
    setState(309);
    match(TestFlowDSLParser::CALL_KW);
    setState(310);
    pathExpr();
    setState(312);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::LBRACE) {
      setState(311);
      jsonObject();
    }
    setState(315);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(314);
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
  enterRule(_localctx, 36, TestFlowDSLParser::RuleFaultAction);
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
    setState(317);
    match(TestFlowDSLParser::FAULT_KW);
    setState(318);
    pathExpr();
    setState(320);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::LBRACE) {
      setState(319);
      jsonObject();
    }
    setState(323);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(322);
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
  enterRule(_localctx, 38, TestFlowDSLParser::RuleWaitAction);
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
    setState(325);
    match(TestFlowDSLParser::WAIT_KW);
    setState(326);
    durationVal();
    setState(328);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(327);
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
  enterRule(_localctx, 40, TestFlowDSLParser::RuleWaitUntilAction);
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
    setState(330);
    match(TestFlowDSLParser::WAIT_UNTIL_KW);
    setState(331);
    pathExpr();
    setState(332);
    compareOp();
    setState(333);
    literalValue();
    setState(334);
    match(TestFlowDSLParser::TIMEOUT_KW);
    setState(335);
    durationVal();
    setState(337);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(336);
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
  enterRule(_localctx, 42, TestFlowDSLParser::RuleDrmsAction);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(345);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::DRMS_RAW_STMT: {
        enterOuterAlt(_localctx, 1);
        setState(339);
        match(TestFlowDSLParser::DRMS_RAW_STMT);
        break;
      }

      case TestFlowDSLParser::DRMS_KW: {
        enterOuterAlt(_localctx, 2);
        setState(340);
        match(TestFlowDSLParser::DRMS_KW);
        setState(342);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COLON) {
          setState(341);
          match(TestFlowDSLParser::COLON);
        }
        setState(344);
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
  enterRule(_localctx, 44, TestFlowDSLParser::RuleAssertAction);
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
    setState(347);
    match(TestFlowDSLParser::ASSERT_KW);
    setState(348);
    conditionExpr(0);
    setState(350);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::WITHIN_KW

    || _la == TestFlowDSLParser::HOLD_KW) {
      setState(349);
      assertTiming();
    }
    setState(353);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::OBSERVE_KW) {
      setState(352);
      observeClause();
    }
    setState(356);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(355);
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
  enterRule(_localctx, 46, TestFlowDSLParser::RuleAssertTiming);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(362);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::WITHIN_KW: {
        enterOuterAlt(_localctx, 1);
        setState(358);
        match(TestFlowDSLParser::WITHIN_KW);
        setState(359);
        durationVal();
        break;
      }

      case TestFlowDSLParser::HOLD_KW: {
        enterOuterAlt(_localctx, 2);
        setState(360);
        match(TestFlowDSLParser::HOLD_KW);
        setState(361);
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
  enterRule(_localctx, 48, TestFlowDSLParser::RuleObserveClause);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(364);
    match(TestFlowDSLParser::OBSERVE_KW);
    setState(365);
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
  size_t startState = 50;
  enterRecursionRule(_localctx, 50, TestFlowDSLParser::RuleConditionExpr, precedence);

    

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
    setState(373);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::LPAREN: {
        _localctx = _tracker.createInstance<CondParenContext>(_localctx);
        _ctx = _localctx;
        previousContext = _localctx;

        setState(368);
        match(TestFlowDSLParser::LPAREN);
        setState(369);
        conditionExpr(0);
        setState(370);
        match(TestFlowDSLParser::RPAREN);
        break;
      }

      case TestFlowDSLParser::RESOURCE_PATH:
      case TestFlowDSLParser::PARAM_REF:
      case TestFlowDSLParser::STRING: {
        _localctx = _tracker.createInstance<CondAtomContext>(_localctx);
        _ctx = _localctx;
        previousContext = _localctx;
        setState(372);
        atomicCondition();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    _ctx->stop = _input->LT(-1);
    setState(383);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 54, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        setState(381);
        _errHandler->sync(this);
        switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 53, _ctx)) {
        case 1: {
          auto newContext = _tracker.createInstance<CondAndContext>(_tracker.createInstance<ConditionExprContext>(parentContext, parentState));
          _localctx = newContext;
          pushNewRecursionContext(newContext, startState, RuleConditionExpr);
          setState(375);

          if (!(precpred(_ctx, 4))) throw FailedPredicateException(this, "precpred(_ctx, 4)");
          setState(376);
          match(TestFlowDSLParser::AND);
          setState(377);
          conditionExpr(5);
          break;
        }

        case 2: {
          auto newContext = _tracker.createInstance<CondOrContext>(_tracker.createInstance<ConditionExprContext>(parentContext, parentState));
          _localctx = newContext;
          pushNewRecursionContext(newContext, startState, RuleConditionExpr);
          setState(378);

          if (!(precpred(_ctx, 3))) throw FailedPredicateException(this, "precpred(_ctx, 3)");
          setState(379);
          match(TestFlowDSLParser::OR);
          setState(380);
          conditionExpr(4);
          break;
        }

        default:
          break;
        } 
      }
      setState(385);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 54, _ctx);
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
  enterRule(_localctx, 52, TestFlowDSLParser::RuleAtomicCondition);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(396);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 55, _ctx)) {
    case 1: {
      _localctx = _tracker.createInstance<TestFlowDSLParser::CondAbsDiffContext>(_localctx);
      enterOuterAlt(_localctx, 1);
      setState(386);
      pathExpr();
      setState(387);
      match(TestFlowDSLParser::ERR_LE_KW);
      setState(388);
      pathExpr();
      setState(389);
      match(TestFlowDSLParser::COLON);
      setState(390);
      scalarNumber();
      break;
    }

    case 2: {
      _localctx = _tracker.createInstance<TestFlowDSLParser::CondCompareContext>(_localctx);
      enterOuterAlt(_localctx, 2);
      setState(392);
      pathExpr();
      setState(393);
      compareOp();
      setState(394);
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
  enterRule(_localctx, 54, TestFlowDSLParser::RuleCompareOp);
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
    setState(398);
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
  enterRule(_localctx, 56, TestFlowDSLParser::RuleNodeList);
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
    setState(400);
    match(TestFlowDSLParser::LBRACKET);
    setState(401);
    nodeRef();
    setState(406);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == TestFlowDSLParser::COMMA) {
      setState(402);
      match(TestFlowDSLParser::COMMA);
      setState(403);
      nodeRef();
      setState(408);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(409);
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

TestFlowDSLParser::NodeRefContext* TestFlowDSLParser::BracketTargetContext::nodeRef() {
  return getRuleContext<TestFlowDSLParser::NodeRefContext>(0);
}

tree::TerminalNode* TestFlowDSLParser::BracketTargetContext::RBRACKET() {
  return getToken(TestFlowDSLParser::RBRACKET, 0);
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
  enterRule(_localctx, 58, TestFlowDSLParser::RuleBracketTarget);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(411);
    match(TestFlowDSLParser::LBRACKET);
    setState(412);
    nodeRef();
    setState(413);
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
  enterRule(_localctx, 60, TestFlowDSLParser::RuleNodeRef);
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
    setState(415);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::PARAM_REF)
      | (1ULL << TestFlowDSLParser::STRING)
      | (1ULL << TestFlowDSLParser::IDENT))) != 0))) {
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
  enterRule(_localctx, 62, TestFlowDSLParser::RuleStepId);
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
    setState(417);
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
  enterRule(_localctx, 64, TestFlowDSLParser::RulePathExpr);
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
    setState(419);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::RESOURCE_PATH)
      | (1ULL << TestFlowDSLParser::PARAM_REF)
      | (1ULL << TestFlowDSLParser::STRING))) != 0))) {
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
  enterRule(_localctx, 66, TestFlowDSLParser::RuleDurationVal);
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
    setState(421);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::PARAM_DURATION_MS)
      | (1ULL << TestFlowDSLParser::PARAM_REF)
      | (1ULL << TestFlowDSLParser::DURATION_MS)
      | (1ULL << TestFlowDSLParser::INTEGER))) != 0))) {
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
  enterRule(_localctx, 68, TestFlowDSLParser::RuleScalarNumber);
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
    setState(423);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::PARAM_REF)
      | (1ULL << TestFlowDSLParser::FLOAT)
      | (1ULL << TestFlowDSLParser::INTEGER))) != 0))) {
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
  enterRule(_localctx, 70, TestFlowDSLParser::RuleTextValue);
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
    setState(425);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::PARAM_REF)
      | (1ULL << TestFlowDSLParser::STRING)
      | (1ULL << TestFlowDSLParser::IDENT))) != 0))) {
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
  enterRule(_localctx, 72, TestFlowDSLParser::RuleJsonObject);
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
    setState(427);
    match(TestFlowDSLParser::LBRACE);
    setState(439);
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
      | (1ULL << TestFlowDSLParser::CONTAINS_KW)
      | (1ULL << TestFlowDSLParser::STRING)
      | (1ULL << TestFlowDSLParser::IDENT))) != 0)) {
      setState(428);
      jsonPair();
      setState(433);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 57, _ctx);
      while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
        if (alt == 1) {
          setState(429);
          match(TestFlowDSLParser::COMMA);
          setState(430);
          jsonPair(); 
        }
        setState(435);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 57, _ctx);
      }
      setState(437);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COMMA) {
        setState(436);
        match(TestFlowDSLParser::COMMA);
      }
    }
    setState(441);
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
  enterRule(_localctx, 74, TestFlowDSLParser::RuleJsonPair);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(443);
    jsonKey();
    setState(444);
    match(TestFlowDSLParser::COLON);
    setState(445);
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
  enterRule(_localctx, 76, TestFlowDSLParser::RuleJsonKey);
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
    setState(447);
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
      | (1ULL << TestFlowDSLParser::CONTAINS_KW)
      | (1ULL << TestFlowDSLParser::STRING)
      | (1ULL << TestFlowDSLParser::IDENT))) != 0))) {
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
  enterRule(_localctx, 78, TestFlowDSLParser::RuleJsonValue);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(461);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STRING: {
        enterOuterAlt(_localctx, 1);
        setState(449);
        match(TestFlowDSLParser::STRING);
        break;
      }

      case TestFlowDSLParser::FLOAT: {
        enterOuterAlt(_localctx, 2);
        setState(450);
        match(TestFlowDSLParser::FLOAT);
        break;
      }

      case TestFlowDSLParser::INTEGER: {
        enterOuterAlt(_localctx, 3);
        setState(451);
        match(TestFlowDSLParser::INTEGER);
        break;
      }

      case TestFlowDSLParser::TRUE_KW: {
        enterOuterAlt(_localctx, 4);
        setState(452);
        match(TestFlowDSLParser::TRUE_KW);
        break;
      }

      case TestFlowDSLParser::FALSE_KW: {
        enterOuterAlt(_localctx, 5);
        setState(453);
        match(TestFlowDSLParser::FALSE_KW);
        break;
      }

      case TestFlowDSLParser::NULL_KW: {
        enterOuterAlt(_localctx, 6);
        setState(454);
        match(TestFlowDSLParser::NULL_KW);
        break;
      }

      case TestFlowDSLParser::PARAM_REF: {
        enterOuterAlt(_localctx, 7);
        setState(455);
        match(TestFlowDSLParser::PARAM_REF);
        break;
      }

      case TestFlowDSLParser::DURATION_MS: {
        enterOuterAlt(_localctx, 8);
        setState(456);
        match(TestFlowDSLParser::DURATION_MS);
        break;
      }

      case TestFlowDSLParser::PARAM_DURATION_MS: {
        enterOuterAlt(_localctx, 9);
        setState(457);
        match(TestFlowDSLParser::PARAM_DURATION_MS);
        break;
      }

      case TestFlowDSLParser::RESOURCE_PATH: {
        enterOuterAlt(_localctx, 10);
        setState(458);
        match(TestFlowDSLParser::RESOURCE_PATH);
        break;
      }

      case TestFlowDSLParser::LBRACE: {
        enterOuterAlt(_localctx, 11);
        setState(459);
        jsonObject();
        break;
      }

      case TestFlowDSLParser::LBRACKET: {
        enterOuterAlt(_localctx, 12);
        setState(460);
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
  enterRule(_localctx, 80, TestFlowDSLParser::RuleJsonArray);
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
    setState(463);
    match(TestFlowDSLParser::LBRACKET);
    setState(475);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::TRUE_KW)
      | (1ULL << TestFlowDSLParser::FALSE_KW)
      | (1ULL << TestFlowDSLParser::NULL_KW)
      | (1ULL << TestFlowDSLParser::LBRACE)
      | (1ULL << TestFlowDSLParser::LBRACKET)
      | (1ULL << TestFlowDSLParser::RESOURCE_PATH)
      | (1ULL << TestFlowDSLParser::PARAM_DURATION_MS)
      | (1ULL << TestFlowDSLParser::PARAM_REF)
      | (1ULL << TestFlowDSLParser::DURATION_MS)
      | (1ULL << TestFlowDSLParser::FLOAT)
      | (1ULL << TestFlowDSLParser::INTEGER)
      | (1ULL << TestFlowDSLParser::STRING))) != 0)) {
      setState(464);
      jsonValue();
      setState(469);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 61, _ctx);
      while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
        if (alt == 1) {
          setState(465);
          match(TestFlowDSLParser::COMMA);
          setState(466);
          jsonValue(); 
        }
        setState(471);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 61, _ctx);
      }
      setState(473);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COMMA) {
        setState(472);
        match(TestFlowDSLParser::COMMA);
      }
    }
    setState(477);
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
  enterRule(_localctx, 82, TestFlowDSLParser::RuleLiteralValue);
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
    setState(479);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << TestFlowDSLParser::TRUE_KW)
      | (1ULL << TestFlowDSLParser::FALSE_KW)
      | (1ULL << TestFlowDSLParser::NULL_KW)
      | (1ULL << TestFlowDSLParser::RESOURCE_PATH)
      | (1ULL << TestFlowDSLParser::PARAM_DURATION_MS)
      | (1ULL << TestFlowDSLParser::PARAM_REF)
      | (1ULL << TestFlowDSLParser::DURATION_MS)
      | (1ULL << TestFlowDSLParser::FLOAT)
      | (1ULL << TestFlowDSLParser::INTEGER)
      | (1ULL << TestFlowDSLParser::STRING)
      | (1ULL << TestFlowDSLParser::IDENT))) != 0))) {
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
    case 25: return conditionExprSempred(antlrcpp::downCast<ConditionExprContext *>(context), predicateIndex);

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
