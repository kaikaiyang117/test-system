
// Generated from /home/mars/thesis-project/backend/grammar/TestFlowDSL.g4 by ANTLR 4.10.1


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
  	4,1,64,480,2,0,7,0,2,1,7,1,2,2,7,2,2,3,7,3,2,4,7,4,2,5,7,5,2,6,7,6,2,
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
  	7,185,8,7,1,7,1,7,1,7,1,7,3,7,191,8,7,1,7,1,7,5,7,195,8,7,10,7,12,7,198,
  	9,7,1,7,3,7,201,8,7,1,8,1,8,1,8,3,8,206,8,8,1,9,1,9,1,9,1,9,1,9,1,9,1,
  	9,1,9,3,9,216,8,9,1,10,1,10,1,10,1,10,3,10,222,8,10,1,10,1,10,3,10,226,
  	8,10,1,11,1,11,3,11,230,8,11,1,11,1,11,3,11,234,8,11,1,12,1,12,1,12,3,
  	12,239,8,12,1,12,1,12,5,12,243,8,12,10,12,12,12,246,9,12,1,12,1,12,1,
  	12,1,12,1,12,3,12,253,8,12,1,12,3,12,256,8,12,1,12,4,12,259,8,12,11,12,
  	12,12,260,3,12,263,8,12,1,13,1,13,3,13,267,8,13,1,14,1,14,3,14,271,8,
  	14,1,14,1,14,1,14,1,14,1,14,5,14,278,8,14,10,14,12,14,281,9,14,1,14,1,
  	14,3,14,285,8,14,1,15,1,15,1,15,5,15,290,8,15,10,15,12,15,293,9,15,1,
  	15,1,15,1,15,3,15,298,8,15,1,16,1,16,1,16,1,16,1,16,1,16,3,16,306,8,16,
  	1,17,1,17,1,17,3,17,311,8,17,1,17,3,17,314,8,17,1,18,1,18,1,18,3,18,319,
  	8,18,1,18,3,18,322,8,18,1,19,1,19,1,19,3,19,327,8,19,1,20,1,20,1,20,1,
  	20,1,20,1,20,1,20,3,20,336,8,20,1,21,1,21,1,21,3,21,341,8,21,1,21,3,21,
  	344,8,21,1,22,1,22,1,22,3,22,349,8,22,1,22,3,22,352,8,22,1,22,3,22,355,
  	8,22,1,23,1,23,1,23,1,23,3,23,361,8,23,1,24,1,24,1,24,1,25,1,25,1,25,
  	1,25,1,25,1,25,3,25,372,8,25,1,25,1,25,1,25,1,25,1,25,1,25,5,25,380,8,
  	25,10,25,12,25,383,9,25,1,26,1,26,1,26,1,26,1,26,1,26,1,26,1,26,1,26,
  	1,26,3,26,395,8,26,1,27,1,27,1,28,1,28,1,28,1,28,5,28,403,8,28,10,28,
  	12,28,406,9,28,1,28,1,28,1,29,1,29,1,29,1,29,1,30,1,30,1,31,1,31,1,32,
  	1,32,1,33,1,33,1,34,1,34,1,35,1,35,1,36,1,36,1,36,1,36,5,36,430,8,36,
  	10,36,12,36,433,9,36,1,36,3,36,436,8,36,3,36,438,8,36,1,36,1,36,1,37,
  	1,37,1,37,1,37,1,38,1,38,1,39,1,39,1,39,1,39,1,39,1,39,1,39,1,39,1,39,
  	1,39,1,39,1,39,3,39,460,8,39,1,40,1,40,1,40,1,40,5,40,466,8,40,10,40,
  	12,40,469,9,40,1,40,3,40,472,8,40,3,40,474,8,40,1,40,1,40,1,41,1,41,1,
  	41,0,1,50,42,0,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30,32,34,36,38,40,
  	42,44,46,48,50,52,54,56,58,60,62,64,66,68,70,72,74,76,78,80,82,0,9,1,
  	0,4,6,2,0,28,28,36,42,2,0,54,54,58,59,2,0,57,57,59,59,3,0,52,52,54,54,
  	58,58,2,0,53,55,57,57,2,0,54,54,56,57,7,0,1,3,7,9,14,14,20,22,24,24,28,
  	28,58,59,2,0,30,32,52,59,516,0,85,1,0,0,0,2,101,1,0,0,0,4,106,1,0,0,0,
  	6,135,1,0,0,0,8,137,1,0,0,0,10,142,1,0,0,0,12,173,1,0,0,0,14,175,1,0,
  	0,0,16,205,1,0,0,0,18,207,1,0,0,0,20,217,1,0,0,0,22,227,1,0,0,0,24,262,
  	1,0,0,0,26,266,1,0,0,0,28,268,1,0,0,0,30,297,1,0,0,0,32,305,1,0,0,0,34,
  	307,1,0,0,0,36,315,1,0,0,0,38,323,1,0,0,0,40,328,1,0,0,0,42,343,1,0,0,
  	0,44,345,1,0,0,0,46,360,1,0,0,0,48,362,1,0,0,0,50,371,1,0,0,0,52,394,
  	1,0,0,0,54,396,1,0,0,0,56,398,1,0,0,0,58,409,1,0,0,0,60,413,1,0,0,0,62,
  	415,1,0,0,0,64,417,1,0,0,0,66,419,1,0,0,0,68,421,1,0,0,0,70,423,1,0,0,
  	0,72,425,1,0,0,0,74,441,1,0,0,0,76,445,1,0,0,0,78,459,1,0,0,0,80,461,
  	1,0,0,0,82,477,1,0,0,0,84,86,3,2,1,0,85,84,1,0,0,0,85,86,1,0,0,0,86,90,
  	1,0,0,0,87,89,3,4,2,0,88,87,1,0,0,0,89,92,1,0,0,0,90,88,1,0,0,0,90,91,
  	1,0,0,0,91,96,1,0,0,0,92,90,1,0,0,0,93,95,3,6,3,0,94,93,1,0,0,0,95,98,
  	1,0,0,0,96,94,1,0,0,0,96,97,1,0,0,0,97,99,1,0,0,0,98,96,1,0,0,0,99,100,
  	5,0,0,1,100,1,1,0,0,0,101,102,5,1,0,0,102,104,3,70,35,0,103,105,5,51,
  	0,0,104,103,1,0,0,0,104,105,1,0,0,0,105,3,1,0,0,0,106,107,5,2,0,0,107,
  	108,5,59,0,0,108,109,5,40,0,0,109,111,3,82,41,0,110,112,5,51,0,0,111,
  	110,1,0,0,0,111,112,1,0,0,0,112,5,1,0,0,0,113,114,5,3,0,0,114,115,3,8,
  	4,0,115,119,5,43,0,0,116,118,3,10,5,0,117,116,1,0,0,0,118,121,1,0,0,0,
  	119,117,1,0,0,0,119,120,1,0,0,0,120,122,1,0,0,0,121,119,1,0,0,0,122,123,
  	5,44,0,0,123,136,1,0,0,0,124,125,5,3,0,0,125,127,3,8,4,0,126,128,5,50,
  	0,0,127,126,1,0,0,0,127,128,1,0,0,0,128,132,1,0,0,0,129,131,3,10,5,0,
  	130,129,1,0,0,0,131,134,1,0,0,0,132,130,1,0,0,0,132,133,1,0,0,0,133,136,
  	1,0,0,0,134,132,1,0,0,0,135,113,1,0,0,0,135,124,1,0,0,0,136,7,1,0,0,0,
  	137,138,7,0,0,0,138,9,1,0,0,0,139,143,3,12,6,0,140,143,3,14,7,0,141,143,
  	3,16,8,0,142,139,1,0,0,0,142,140,1,0,0,0,142,141,1,0,0,0,143,11,1,0,0,
  	0,144,145,5,7,0,0,145,146,3,56,28,0,146,147,5,8,0,0,147,148,3,66,33,0,
  	148,149,5,43,0,0,149,156,5,52,0,0,150,152,5,49,0,0,151,150,1,0,0,0,151,
  	152,1,0,0,0,152,153,1,0,0,0,153,155,5,52,0,0,154,151,1,0,0,0,155,158,
  	1,0,0,0,156,154,1,0,0,0,156,157,1,0,0,0,157,159,1,0,0,0,158,156,1,0,0,
  	0,159,160,5,44,0,0,160,174,1,0,0,0,161,162,5,7,0,0,162,163,3,56,28,0,
  	163,164,5,8,0,0,164,166,3,66,33,0,165,167,5,50,0,0,166,165,1,0,0,0,166,
  	167,1,0,0,0,167,169,1,0,0,0,168,170,5,52,0,0,169,168,1,0,0,0,170,171,
  	1,0,0,0,171,169,1,0,0,0,171,172,1,0,0,0,172,174,1,0,0,0,173,144,1,0,0,
  	0,173,161,1,0,0,0,174,13,1,0,0,0,175,177,5,23,0,0,176,178,3,62,31,0,177,
  	176,1,0,0,0,177,178,1,0,0,0,178,179,1,0,0,0,179,180,5,47,0,0,180,181,
  	3,50,25,0,181,184,5,48,0,0,182,183,5,24,0,0,183,185,3,66,33,0,184,182,
  	1,0,0,0,184,185,1,0,0,0,185,200,1,0,0,0,186,187,5,33,0,0,187,188,3,58,
  	29,0,188,190,3,32,16,0,189,191,5,51,0,0,190,189,1,0,0,0,190,191,1,0,0,
  	0,191,201,1,0,0,0,192,196,5,43,0,0,193,195,3,16,8,0,194,193,1,0,0,0,195,
  	198,1,0,0,0,196,194,1,0,0,0,196,197,1,0,0,0,197,199,1,0,0,0,198,196,1,
  	0,0,0,199,201,5,44,0,0,200,186,1,0,0,0,200,192,1,0,0,0,201,15,1,0,0,0,
  	202,206,3,20,10,0,203,206,3,24,12,0,204,206,3,28,14,0,205,202,1,0,0,0,
  	205,203,1,0,0,0,205,204,1,0,0,0,206,17,1,0,0,0,207,208,5,21,0,0,208,209,
  	5,45,0,0,209,210,3,66,33,0,210,211,5,49,0,0,211,212,3,66,33,0,212,215,
  	5,46,0,0,213,214,5,22,0,0,214,216,3,62,31,0,215,213,1,0,0,0,215,216,1,
  	0,0,0,216,19,1,0,0,0,217,218,5,9,0,0,218,219,3,62,31,0,219,221,3,58,29,
  	0,220,222,3,18,9,0,221,220,1,0,0,0,221,222,1,0,0,0,222,223,1,0,0,0,223,
  	225,3,32,16,0,224,226,5,51,0,0,225,224,1,0,0,0,225,226,1,0,0,0,226,21,
  	1,0,0,0,227,229,3,58,29,0,228,230,3,18,9,0,229,228,1,0,0,0,229,230,1,
  	0,0,0,230,231,1,0,0,0,231,233,3,32,16,0,232,234,5,51,0,0,233,232,1,0,
  	0,0,233,234,1,0,0,0,234,23,1,0,0,0,235,236,5,25,0,0,236,238,3,62,31,0,
  	237,239,5,58,0,0,238,237,1,0,0,0,238,239,1,0,0,0,239,240,1,0,0,0,240,
  	244,5,43,0,0,241,243,3,26,13,0,242,241,1,0,0,0,243,246,1,0,0,0,244,242,
  	1,0,0,0,244,245,1,0,0,0,245,247,1,0,0,0,246,244,1,0,0,0,247,248,5,44,
  	0,0,248,263,1,0,0,0,249,250,5,25,0,0,250,252,3,62,31,0,251,253,5,58,0,
  	0,252,251,1,0,0,0,252,253,1,0,0,0,253,255,1,0,0,0,254,256,5,50,0,0,255,
  	254,1,0,0,0,255,256,1,0,0,0,256,258,1,0,0,0,257,259,3,22,11,0,258,257,
  	1,0,0,0,259,260,1,0,0,0,260,258,1,0,0,0,260,261,1,0,0,0,261,263,1,0,0,
  	0,262,235,1,0,0,0,262,249,1,0,0,0,263,25,1,0,0,0,264,267,3,20,10,0,265,
  	267,3,22,11,0,266,264,1,0,0,0,266,265,1,0,0,0,267,27,1,0,0,0,268,270,
  	5,26,0,0,269,271,3,62,31,0,270,269,1,0,0,0,270,271,1,0,0,0,271,272,1,
  	0,0,0,272,273,5,47,0,0,273,274,3,50,25,0,274,275,5,48,0,0,275,279,5,43,
  	0,0,276,278,3,16,8,0,277,276,1,0,0,0,278,281,1,0,0,0,279,277,1,0,0,0,
  	279,280,1,0,0,0,280,282,1,0,0,0,281,279,1,0,0,0,282,284,5,44,0,0,283,
  	285,3,30,15,0,284,283,1,0,0,0,284,285,1,0,0,0,285,29,1,0,0,0,286,287,
  	5,27,0,0,287,291,5,43,0,0,288,290,3,16,8,0,289,288,1,0,0,0,290,293,1,
  	0,0,0,291,289,1,0,0,0,291,292,1,0,0,0,292,294,1,0,0,0,293,291,1,0,0,0,
  	294,298,5,44,0,0,295,296,5,27,0,0,296,298,3,28,14,0,297,286,1,0,0,0,297,
  	295,1,0,0,0,298,31,1,0,0,0,299,306,3,34,17,0,300,306,3,36,18,0,301,306,
  	3,38,19,0,302,306,3,40,20,0,303,306,3,42,21,0,304,306,3,44,22,0,305,299,
  	1,0,0,0,305,300,1,0,0,0,305,301,1,0,0,0,305,302,1,0,0,0,305,303,1,0,0,
  	0,305,304,1,0,0,0,306,33,1,0,0,0,307,308,5,10,0,0,308,310,3,64,32,0,309,
  	311,3,72,36,0,310,309,1,0,0,0,310,311,1,0,0,0,311,313,1,0,0,0,312,314,
  	5,58,0,0,313,312,1,0,0,0,313,314,1,0,0,0,314,35,1,0,0,0,315,316,5,11,
  	0,0,316,318,3,64,32,0,317,319,3,72,36,0,318,317,1,0,0,0,318,319,1,0,0,
  	0,319,321,1,0,0,0,320,322,5,58,0,0,321,320,1,0,0,0,321,322,1,0,0,0,322,
  	37,1,0,0,0,323,324,5,13,0,0,324,326,3,66,33,0,325,327,5,58,0,0,326,325,
  	1,0,0,0,326,327,1,0,0,0,327,39,1,0,0,0,328,329,5,12,0,0,329,330,3,64,
  	32,0,330,331,3,54,27,0,331,332,3,82,41,0,332,333,5,14,0,0,333,335,3,66,
  	33,0,334,336,5,58,0,0,335,334,1,0,0,0,335,336,1,0,0,0,336,41,1,0,0,0,
  	337,344,5,15,0,0,338,340,5,16,0,0,339,341,5,50,0,0,340,339,1,0,0,0,340,
  	341,1,0,0,0,341,342,1,0,0,0,342,344,5,58,0,0,343,337,1,0,0,0,343,338,
  	1,0,0,0,344,43,1,0,0,0,345,346,5,17,0,0,346,348,3,50,25,0,347,349,3,46,
  	23,0,348,347,1,0,0,0,348,349,1,0,0,0,349,351,1,0,0,0,350,352,3,48,24,
  	0,351,350,1,0,0,0,351,352,1,0,0,0,352,354,1,0,0,0,353,355,5,58,0,0,354,
  	353,1,0,0,0,354,355,1,0,0,0,355,45,1,0,0,0,356,357,5,18,0,0,357,361,3,
  	66,33,0,358,359,5,19,0,0,359,361,3,66,33,0,360,356,1,0,0,0,360,358,1,
  	0,0,0,361,47,1,0,0,0,362,363,5,20,0,0,363,364,3,66,33,0,364,49,1,0,0,
  	0,365,366,6,25,-1,0,366,367,5,47,0,0,367,368,3,50,25,0,368,369,5,48,0,
  	0,369,372,1,0,0,0,370,372,3,52,26,0,371,365,1,0,0,0,371,370,1,0,0,0,372,
  	381,1,0,0,0,373,374,10,4,0,0,374,375,5,34,0,0,375,380,3,50,25,5,376,377,
  	10,3,0,0,377,378,5,35,0,0,378,380,3,50,25,4,379,373,1,0,0,0,379,376,1,
  	0,0,0,380,383,1,0,0,0,381,379,1,0,0,0,381,382,1,0,0,0,382,51,1,0,0,0,
  	383,381,1,0,0,0,384,385,3,64,32,0,385,386,5,29,0,0,386,387,3,64,32,0,
  	387,388,5,50,0,0,388,389,3,68,34,0,389,395,1,0,0,0,390,391,3,64,32,0,
  	391,392,3,54,27,0,392,393,3,82,41,0,393,395,1,0,0,0,394,384,1,0,0,0,394,
  	390,1,0,0,0,395,53,1,0,0,0,396,397,7,1,0,0,397,55,1,0,0,0,398,399,5,45,
  	0,0,399,404,3,60,30,0,400,401,5,49,0,0,401,403,3,60,30,0,402,400,1,0,
  	0,0,403,406,1,0,0,0,404,402,1,0,0,0,404,405,1,0,0,0,405,407,1,0,0,0,406,
  	404,1,0,0,0,407,408,5,46,0,0,408,57,1,0,0,0,409,410,5,45,0,0,410,411,
  	3,60,30,0,411,412,5,46,0,0,412,59,1,0,0,0,413,414,7,2,0,0,414,61,1,0,
  	0,0,415,416,7,3,0,0,416,63,1,0,0,0,417,418,7,4,0,0,418,65,1,0,0,0,419,
  	420,7,5,0,0,420,67,1,0,0,0,421,422,7,6,0,0,422,69,1,0,0,0,423,424,7,2,
  	0,0,424,71,1,0,0,0,425,437,5,43,0,0,426,431,3,74,37,0,427,428,5,49,0,
  	0,428,430,3,74,37,0,429,427,1,0,0,0,430,433,1,0,0,0,431,429,1,0,0,0,431,
  	432,1,0,0,0,432,435,1,0,0,0,433,431,1,0,0,0,434,436,5,49,0,0,435,434,
  	1,0,0,0,435,436,1,0,0,0,436,438,1,0,0,0,437,426,1,0,0,0,437,438,1,0,0,
  	0,438,439,1,0,0,0,439,440,5,44,0,0,440,73,1,0,0,0,441,442,3,76,38,0,442,
  	443,5,50,0,0,443,444,3,78,39,0,444,75,1,0,0,0,445,446,7,7,0,0,446,77,
  	1,0,0,0,447,460,5,58,0,0,448,460,5,56,0,0,449,460,5,57,0,0,450,460,5,
  	30,0,0,451,460,5,31,0,0,452,460,5,32,0,0,453,460,5,54,0,0,454,460,5,55,
  	0,0,455,460,5,53,0,0,456,460,5,52,0,0,457,460,3,72,36,0,458,460,3,80,
  	40,0,459,447,1,0,0,0,459,448,1,0,0,0,459,449,1,0,0,0,459,450,1,0,0,0,
  	459,451,1,0,0,0,459,452,1,0,0,0,459,453,1,0,0,0,459,454,1,0,0,0,459,455,
  	1,0,0,0,459,456,1,0,0,0,459,457,1,0,0,0,459,458,1,0,0,0,460,79,1,0,0,
  	0,461,473,5,45,0,0,462,467,3,78,39,0,463,464,5,49,0,0,464,466,3,78,39,
  	0,465,463,1,0,0,0,466,469,1,0,0,0,467,465,1,0,0,0,467,468,1,0,0,0,468,
  	471,1,0,0,0,469,467,1,0,0,0,470,472,5,49,0,0,471,470,1,0,0,0,471,472,
  	1,0,0,0,472,474,1,0,0,0,473,462,1,0,0,0,473,474,1,0,0,0,474,475,1,0,0,
  	0,475,476,5,46,0,0,476,81,1,0,0,0,477,478,7,8,0,0,478,83,1,0,0,0,63,85,
  	90,96,104,111,119,127,132,135,142,151,156,166,171,173,177,184,190,196,
  	200,205,215,221,225,229,233,238,244,252,255,260,262,266,270,279,284,291,
  	297,305,310,313,318,321,326,335,340,343,348,351,354,360,371,379,381,394,
  	404,431,435,437,459,467,471,473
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

TestFlowDSLParser::BracketTargetContext* TestFlowDSLParser::EventWatcherDeclContext::bracketTarget() {
  return getRuleContext<TestFlowDSLParser::BracketTargetContext>(0);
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
    setState(200);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::ARROW: {
        setState(186);
        match(TestFlowDSLParser::ARROW);
        setState(187);
        bracketTarget();
        setState(188);
        actionBody();
        setState(190);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::SEMI) {
          setState(189);
          match(TestFlowDSLParser::SEMI);
        }
        break;
      }

      case TestFlowDSLParser::LBRACE: {
        setState(192);
        match(TestFlowDSLParser::LBRACE);
        setState(196);
        _errHandler->sync(this);
        _la = _input->LA(1);
        while ((((_la & ~ 0x3fULL) == 0) &&
          ((1ULL << _la) & ((1ULL << TestFlowDSLParser::STEP_KW)
          | (1ULL << TestFlowDSLParser::PARALLEL_KW)
          | (1ULL << TestFlowDSLParser::IF_KW))) != 0)) {
          setState(193);
          stageItem();
          setState(198);
          _errHandler->sync(this);
          _la = _input->LA(1);
        }
        setState(199);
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
    setState(205);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STEP_KW: {
        enterOuterAlt(_localctx, 1);
        setState(202);
        stepStmt();
        break;
      }

      case TestFlowDSLParser::PARALLEL_KW: {
        enterOuterAlt(_localctx, 2);
        setState(203);
        parallelBlock();
        break;
      }

      case TestFlowDSLParser::IF_KW: {
        enterOuterAlt(_localctx, 3);
        setState(204);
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
    setState(207);
    match(TestFlowDSLParser::WINDOW_KW);
    setState(208);
    match(TestFlowDSLParser::LBRACKET);
    setState(209);
    durationVal();
    setState(210);
    match(TestFlowDSLParser::COMMA);
    setState(211);
    durationVal();
    setState(212);
    match(TestFlowDSLParser::RBRACKET);
    setState(215);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::AFTER_KW) {
      setState(213);
      match(TestFlowDSLParser::AFTER_KW);
      setState(214);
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
    setState(217);
    match(TestFlowDSLParser::STEP_KW);
    setState(218);
    stepId();
    setState(219);
    bracketTarget();
    setState(221);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::WINDOW_KW) {
      setState(220);
      timeWindowClause();
    }
    setState(223);
    actionBody();
    setState(225);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(224);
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
    setState(227);
    bracketTarget();
    setState(229);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::WINDOW_KW) {
      setState(228);
      timeWindowClause();
    }
    setState(231);
    actionBody();
    setState(233);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::SEMI) {
      setState(232);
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
    setState(262);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 31, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(235);
      match(TestFlowDSLParser::PARALLEL_KW);
      setState(236);
      stepId();
      setState(238);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::STRING) {
        setState(237);
        match(TestFlowDSLParser::STRING);
      }
      setState(240);
      match(TestFlowDSLParser::LBRACE);
      setState(244);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while (_la == TestFlowDSLParser::STEP_KW

      || _la == TestFlowDSLParser::LBRACKET) {
        setState(241);
        parallelItem();
        setState(246);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(247);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(249);
      match(TestFlowDSLParser::PARALLEL_KW);
      setState(250);
      stepId();
      setState(252);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::STRING) {
        setState(251);
        match(TestFlowDSLParser::STRING);
      }
      setState(255);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COLON) {
        setState(254);
        match(TestFlowDSLParser::COLON);
      }
      setState(258); 
      _errHandler->sync(this);
      _la = _input->LA(1);
      do {
        setState(257);
        legacyBranchStmt();
        setState(260); 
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
    setState(266);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STEP_KW: {
        enterOuterAlt(_localctx, 1);
        setState(264);
        stepStmt();
        break;
      }

      case TestFlowDSLParser::LBRACKET: {
        enterOuterAlt(_localctx, 2);
        setState(265);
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
    setState(268);
    match(TestFlowDSLParser::IF_KW);
    setState(270);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::INTEGER

    || _la == TestFlowDSLParser::IDENT) {
      setState(269);
      stepId();
    }
    setState(272);
    match(TestFlowDSLParser::LPAREN);
    setState(273);
    conditionExpr(0);
    setState(274);
    match(TestFlowDSLParser::RPAREN);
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
    setState(284);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::ELSE_KW) {
      setState(283);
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
    setState(297);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 37, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(286);
      match(TestFlowDSLParser::ELSE_KW);
      setState(287);
      match(TestFlowDSLParser::LBRACE);
      setState(291);
      _errHandler->sync(this);
      _la = _input->LA(1);
      while ((((_la & ~ 0x3fULL) == 0) &&
        ((1ULL << _la) & ((1ULL << TestFlowDSLParser::STEP_KW)
        | (1ULL << TestFlowDSLParser::PARALLEL_KW)
        | (1ULL << TestFlowDSLParser::IF_KW))) != 0)) {
        setState(288);
        stageItem();
        setState(293);
        _errHandler->sync(this);
        _la = _input->LA(1);
      }
      setState(294);
      match(TestFlowDSLParser::RBRACE);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(295);
      match(TestFlowDSLParser::ELSE_KW);
      setState(296);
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
    setState(305);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::CALL_KW: {
        enterOuterAlt(_localctx, 1);
        setState(299);
        callAction();
        break;
      }

      case TestFlowDSLParser::FAULT_KW: {
        enterOuterAlt(_localctx, 2);
        setState(300);
        faultAction();
        break;
      }

      case TestFlowDSLParser::WAIT_KW: {
        enterOuterAlt(_localctx, 3);
        setState(301);
        waitAction();
        break;
      }

      case TestFlowDSLParser::WAIT_UNTIL_KW: {
        enterOuterAlt(_localctx, 4);
        setState(302);
        waitUntilAction();
        break;
      }

      case TestFlowDSLParser::DRMS_RAW_STMT:
      case TestFlowDSLParser::DRMS_KW: {
        enterOuterAlt(_localctx, 5);
        setState(303);
        drmsAction();
        break;
      }

      case TestFlowDSLParser::ASSERT_KW: {
        enterOuterAlt(_localctx, 6);
        setState(304);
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
    setState(307);
    match(TestFlowDSLParser::CALL_KW);
    setState(308);
    pathExpr();
    setState(310);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::LBRACE) {
      setState(309);
      jsonObject();
    }
    setState(313);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(312);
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
    setState(315);
    match(TestFlowDSLParser::FAULT_KW);
    setState(316);
    pathExpr();
    setState(318);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::LBRACE) {
      setState(317);
      jsonObject();
    }
    setState(321);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(320);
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
    setState(323);
    match(TestFlowDSLParser::WAIT_KW);
    setState(324);
    durationVal();
    setState(326);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(325);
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
    setState(328);
    match(TestFlowDSLParser::WAIT_UNTIL_KW);
    setState(329);
    pathExpr();
    setState(330);
    compareOp();
    setState(331);
    literalValue();
    setState(332);
    match(TestFlowDSLParser::TIMEOUT_KW);
    setState(333);
    durationVal();
    setState(335);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(334);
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
    setState(343);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::DRMS_RAW_STMT: {
        enterOuterAlt(_localctx, 1);
        setState(337);
        match(TestFlowDSLParser::DRMS_RAW_STMT);
        break;
      }

      case TestFlowDSLParser::DRMS_KW: {
        enterOuterAlt(_localctx, 2);
        setState(338);
        match(TestFlowDSLParser::DRMS_KW);
        setState(340);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == TestFlowDSLParser::COLON) {
          setState(339);
          match(TestFlowDSLParser::COLON);
        }
        setState(342);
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
    setState(345);
    match(TestFlowDSLParser::ASSERT_KW);
    setState(346);
    conditionExpr(0);
    setState(348);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::WITHIN_KW

    || _la == TestFlowDSLParser::HOLD_KW) {
      setState(347);
      assertTiming();
    }
    setState(351);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::OBSERVE_KW) {
      setState(350);
      observeClause();
    }
    setState(354);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == TestFlowDSLParser::STRING) {
      setState(353);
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
    setState(360);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::WITHIN_KW: {
        enterOuterAlt(_localctx, 1);
        setState(356);
        match(TestFlowDSLParser::WITHIN_KW);
        setState(357);
        durationVal();
        break;
      }

      case TestFlowDSLParser::HOLD_KW: {
        enterOuterAlt(_localctx, 2);
        setState(358);
        match(TestFlowDSLParser::HOLD_KW);
        setState(359);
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
    setState(362);
    match(TestFlowDSLParser::OBSERVE_KW);
    setState(363);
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
    setState(371);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::LPAREN: {
        _localctx = _tracker.createInstance<CondParenContext>(_localctx);
        _ctx = _localctx;
        previousContext = _localctx;

        setState(366);
        match(TestFlowDSLParser::LPAREN);
        setState(367);
        conditionExpr(0);
        setState(368);
        match(TestFlowDSLParser::RPAREN);
        break;
      }

      case TestFlowDSLParser::RESOURCE_PATH:
      case TestFlowDSLParser::PARAM_REF:
      case TestFlowDSLParser::STRING: {
        _localctx = _tracker.createInstance<CondAtomContext>(_localctx);
        _ctx = _localctx;
        previousContext = _localctx;
        setState(370);
        atomicCondition();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    _ctx->stop = _input->LT(-1);
    setState(381);
    _errHandler->sync(this);
    alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 53, _ctx);
    while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
      if (alt == 1) {
        if (!_parseListeners.empty())
          triggerExitRuleEvent();
        previousContext = _localctx;
        setState(379);
        _errHandler->sync(this);
        switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 52, _ctx)) {
        case 1: {
          auto newContext = _tracker.createInstance<CondAndContext>(_tracker.createInstance<ConditionExprContext>(parentContext, parentState));
          _localctx = newContext;
          pushNewRecursionContext(newContext, startState, RuleConditionExpr);
          setState(373);

          if (!(precpred(_ctx, 4))) throw FailedPredicateException(this, "precpred(_ctx, 4)");
          setState(374);
          match(TestFlowDSLParser::AND);
          setState(375);
          conditionExpr(5);
          break;
        }

        case 2: {
          auto newContext = _tracker.createInstance<CondOrContext>(_tracker.createInstance<ConditionExprContext>(parentContext, parentState));
          _localctx = newContext;
          pushNewRecursionContext(newContext, startState, RuleConditionExpr);
          setState(376);

          if (!(precpred(_ctx, 3))) throw FailedPredicateException(this, "precpred(_ctx, 3)");
          setState(377);
          match(TestFlowDSLParser::OR);
          setState(378);
          conditionExpr(4);
          break;
        }

        default:
          break;
        } 
      }
      setState(383);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 53, _ctx);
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
    setState(394);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 54, _ctx)) {
    case 1: {
      _localctx = _tracker.createInstance<TestFlowDSLParser::CondAbsDiffContext>(_localctx);
      enterOuterAlt(_localctx, 1);
      setState(384);
      pathExpr();
      setState(385);
      match(TestFlowDSLParser::ERR_LE_KW);
      setState(386);
      pathExpr();
      setState(387);
      match(TestFlowDSLParser::COLON);
      setState(388);
      scalarNumber();
      break;
    }

    case 2: {
      _localctx = _tracker.createInstance<TestFlowDSLParser::CondCompareContext>(_localctx);
      enterOuterAlt(_localctx, 2);
      setState(390);
      pathExpr();
      setState(391);
      compareOp();
      setState(392);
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
    setState(396);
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
    setState(398);
    match(TestFlowDSLParser::LBRACKET);
    setState(399);
    nodeRef();
    setState(404);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == TestFlowDSLParser::COMMA) {
      setState(400);
      match(TestFlowDSLParser::COMMA);
      setState(401);
      nodeRef();
      setState(406);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(407);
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
    setState(409);
    match(TestFlowDSLParser::LBRACKET);
    setState(410);
    nodeRef();
    setState(411);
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
    setState(413);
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
    setState(415);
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
    setState(417);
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
    setState(419);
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
    setState(421);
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
    setState(423);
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
    setState(425);
    match(TestFlowDSLParser::LBRACE);
    setState(437);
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
      setState(426);
      jsonPair();
      setState(431);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 56, _ctx);
      while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
        if (alt == 1) {
          setState(427);
          match(TestFlowDSLParser::COMMA);
          setState(428);
          jsonPair(); 
        }
        setState(433);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 56, _ctx);
      }
      setState(435);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COMMA) {
        setState(434);
        match(TestFlowDSLParser::COMMA);
      }
    }
    setState(439);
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
    setState(441);
    jsonKey();
    setState(442);
    match(TestFlowDSLParser::COLON);
    setState(443);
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
    setState(445);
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
    setState(459);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case TestFlowDSLParser::STRING: {
        enterOuterAlt(_localctx, 1);
        setState(447);
        match(TestFlowDSLParser::STRING);
        break;
      }

      case TestFlowDSLParser::FLOAT: {
        enterOuterAlt(_localctx, 2);
        setState(448);
        match(TestFlowDSLParser::FLOAT);
        break;
      }

      case TestFlowDSLParser::INTEGER: {
        enterOuterAlt(_localctx, 3);
        setState(449);
        match(TestFlowDSLParser::INTEGER);
        break;
      }

      case TestFlowDSLParser::TRUE_KW: {
        enterOuterAlt(_localctx, 4);
        setState(450);
        match(TestFlowDSLParser::TRUE_KW);
        break;
      }

      case TestFlowDSLParser::FALSE_KW: {
        enterOuterAlt(_localctx, 5);
        setState(451);
        match(TestFlowDSLParser::FALSE_KW);
        break;
      }

      case TestFlowDSLParser::NULL_KW: {
        enterOuterAlt(_localctx, 6);
        setState(452);
        match(TestFlowDSLParser::NULL_KW);
        break;
      }

      case TestFlowDSLParser::PARAM_REF: {
        enterOuterAlt(_localctx, 7);
        setState(453);
        match(TestFlowDSLParser::PARAM_REF);
        break;
      }

      case TestFlowDSLParser::DURATION_MS: {
        enterOuterAlt(_localctx, 8);
        setState(454);
        match(TestFlowDSLParser::DURATION_MS);
        break;
      }

      case TestFlowDSLParser::PARAM_DURATION_MS: {
        enterOuterAlt(_localctx, 9);
        setState(455);
        match(TestFlowDSLParser::PARAM_DURATION_MS);
        break;
      }

      case TestFlowDSLParser::RESOURCE_PATH: {
        enterOuterAlt(_localctx, 10);
        setState(456);
        match(TestFlowDSLParser::RESOURCE_PATH);
        break;
      }

      case TestFlowDSLParser::LBRACE: {
        enterOuterAlt(_localctx, 11);
        setState(457);
        jsonObject();
        break;
      }

      case TestFlowDSLParser::LBRACKET: {
        enterOuterAlt(_localctx, 12);
        setState(458);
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
    setState(461);
    match(TestFlowDSLParser::LBRACKET);
    setState(473);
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
      setState(462);
      jsonValue();
      setState(467);
      _errHandler->sync(this);
      alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 60, _ctx);
      while (alt != 2 && alt != atn::ATN::INVALID_ALT_NUMBER) {
        if (alt == 1) {
          setState(463);
          match(TestFlowDSLParser::COMMA);
          setState(464);
          jsonValue(); 
        }
        setState(469);
        _errHandler->sync(this);
        alt = getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 60, _ctx);
      }
      setState(471);
      _errHandler->sync(this);

      _la = _input->LA(1);
      if (_la == TestFlowDSLParser::COMMA) {
        setState(470);
        match(TestFlowDSLParser::COMMA);
      }
    }
    setState(475);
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
    setState(477);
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
