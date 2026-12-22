
// Generated from DRMSCLI.g4 by ANTLR 4.10.1


#include "DRMSCLIVisitor.h"

#include "DRMSCLIParser.h"


using namespace antlrcpp;

using namespace antlr4;

namespace {

struct DRMSCLIParserStaticData final {
  DRMSCLIParserStaticData(std::vector<std::string> ruleNames,
                        std::vector<std::string> literalNames,
                        std::vector<std::string> symbolicNames)
      : ruleNames(std::move(ruleNames)), literalNames(std::move(literalNames)),
        symbolicNames(std::move(symbolicNames)),
        vocabulary(this->literalNames, this->symbolicNames) {}

  DRMSCLIParserStaticData(const DRMSCLIParserStaticData&) = delete;
  DRMSCLIParserStaticData(DRMSCLIParserStaticData&&) = delete;
  DRMSCLIParserStaticData& operator=(const DRMSCLIParserStaticData&) = delete;
  DRMSCLIParserStaticData& operator=(DRMSCLIParserStaticData&&) = delete;

  std::vector<antlr4::dfa::DFA> decisionToDFA;
  antlr4::atn::PredictionContextCache sharedContextCache;
  const std::vector<std::string> ruleNames;
  const std::vector<std::string> literalNames;
  const std::vector<std::string> symbolicNames;
  const antlr4::dfa::Vocabulary vocabulary;
  antlr4::atn::SerializedATNView serializedATN;
  std::unique_ptr<antlr4::atn::ATN> atn;
};

std::once_flag drmscliParserOnceFlag;
DRMSCLIParserStaticData *drmscliParserStaticData = nullptr;

void drmscliParserInitialize() {
  assert(drmscliParserStaticData == nullptr);
  auto staticData = std::make_unique<DRMSCLIParserStaticData>(
    std::vector<std::string>{
      "program", "statement", "createStatement", "attributeCreateParams", 
      "resourceObjectCreateParams", "tableCreateParams", "retrieveStatement", 
      "discoveryArg", "paginationParams", "paginationArg", "serviceCallingStatement", 
      "updateStatement", "cmdArgs", "literalValue", "dotName", "namedValue", 
      "arrayLiteral", "jsonObject", "jsonPair", "deleteStatement", "createSubscriptionStatement", 
      "statusRef", "subscriptionParams", "deleteSubscriptionStatement", 
      "createDiscoveryStatement", "deleteDiscoveryStatement", "conditionStatement", 
      "condition", "serviceStartStatement", "serviceStopStatement", "createResourceTreeStatement", 
      "resourceId", "stringVal", "boolVal", "dataType", "resourceTypeName", 
      "paramsPair", "keyTypePair", "value", "eventType", "contentType", 
      "serviceName"
    },
    std::vector<std::string>{
      "", "'CREATE'", "", "", "'DELETE'", "'START'", "'STOP'", "'Attribute'", 
      "'DataTable'", "'Command'", "'ResourceObject'", "'ResourceTree'", 
      "", "", "'RESOURCE'", "'TO'", "'TO_CACHE'", "'FROM'", "'WHERE'", "'ON'", 
      "'AS'", "'SERVICE'", "'Columns'", "", "", "", "'STATUS'", "'BasicService'", 
      "'Pagination'", "'SQLRetrieve'", "'true'", "'false'", "'resourceName'", 
      "'type'", "'readOnly'", "'data'", "'columns'", "'depth'", "'resourceTypes'", 
      "'exclusion'", "'limit'", "'offset'", "'length'", "'order'", "'path'", 
      "'sqlCmd'", "'uuid'", "'condition'", "'description'", "'eventType'", 
      "'notificationContentType'", "'name'", "'updated'", "'childCreate'", 
      "'childDelete'", "'deleted'", "'modifiedAttribute'", "'wholeResource'", 
      "'resourceStructureOnly'", "'referenceOnly'", "'descending'", "'ascending'", 
      "'hasChildren'", "'hasColumns'", "'='", "'!='", "'<='", "'>='", "'<'", 
      "'>'", "'&&'", "'||'", "'('", "')'", "'{'", "'}'", "'['", "']'", "','", 
      "':'", "'.'", "';'"
    },
    std::vector<std::string>{
      "", "CREATE", "RETRIEVE", "UPDATE", "DELETE", "START", "STOP", "ATTRIBUTE", 
      "DATA_TABLE", "COMMAND", "RESOURCE_OBJECT", "RESOURCE_TREE", "SUBSCRIPTION", 
      "DISCOVERY", "RESOURCE", "TO", "TO_CACHE", "FROM", "WHERE", "ON", 
      "AS", "SERVICE", "COLUMNS", "EXECUTE", "WITH_KW", "ARGS", "STATUS", 
      "BASIC_SERVICE", "PAGINATION", "SQLRETRIEVE", "TRUE_VAL", "FALSE_VAL", 
      "RESOURCE_NAME", "TYPE", "READ_ONLY", "DATA", "COLUMNS_COLON", "DEPTH", 
      "RESOURCE_TYPES_LPAREN", "EXCLUSION", "LIMIT", "OFFSET", "LENGTHEN", 
      "ORDER", "PATH", "SQL_CMD", "UUID", "CONDITION", "DESCRIPTION", "EVENT_TYPE", 
      "NOTIFICATION_CONTENT_TYPE", "NAME_KW", "UPDATED", "CHILD_CREATE", 
      "CHILD_DELETE", "DELETED", "MODIFIED_ATTRIBUTE", "WHOLE_RESOURCE", 
      "RESOURCE_STRUCTURE_ONLY", "REFERENCE_ONLY", "DESCENDING", "ASCENDING", 
      "HAS_CHILDREN", "HAS_COLUMNS", "EQ", "NEQ", "LTE", "GTE", "LT", "GT", 
      "AND", "OR", "LPAREN", "RPAREN", "LBRACE", "RBRACE", "LBRACKET", "RBRACKET", 
      "COMMA", "COLON", "DOT", "SEMI", "INTEGER", "FLOAT", "STRING", "NAME", 
      "RESOURCE_ID", "WS", "LINE_COMMENT"
    }
  );
  static const int32_t serializedATNSegment[] = {
  	4,1,88,552,2,0,7,0,2,1,7,1,2,2,7,2,2,3,7,3,2,4,7,4,2,5,7,5,2,6,7,6,2,
  	7,7,7,2,8,7,8,2,9,7,9,2,10,7,10,2,11,7,11,2,12,7,12,2,13,7,13,2,14,7,
  	14,2,15,7,15,2,16,7,16,2,17,7,17,2,18,7,18,2,19,7,19,2,20,7,20,2,21,7,
  	21,2,22,7,22,2,23,7,23,2,24,7,24,2,25,7,25,2,26,7,26,2,27,7,27,2,28,7,
  	28,2,29,7,29,2,30,7,30,2,31,7,31,2,32,7,32,2,33,7,33,2,34,7,34,2,35,7,
  	35,2,36,7,36,2,37,7,37,2,38,7,38,2,39,7,39,2,40,7,40,2,41,7,41,1,0,1,
  	0,1,0,5,0,88,8,0,10,0,12,0,91,9,0,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
  	1,1,1,1,1,1,1,1,3,1,106,8,1,1,2,1,2,1,2,1,2,1,2,1,2,1,2,1,2,1,2,1,2,1,
  	2,1,2,1,2,1,2,1,2,1,2,1,2,1,2,1,2,1,2,1,2,3,2,129,8,2,1,2,1,2,1,2,1,3,
  	1,3,1,3,1,3,1,3,1,3,1,3,1,3,1,3,1,3,1,3,1,3,3,3,146,8,3,1,3,1,3,1,3,1,
  	3,3,3,152,8,3,1,4,1,4,1,4,1,4,1,5,1,5,1,5,1,5,1,5,1,5,1,5,1,5,1,5,1,5,
  	1,5,5,5,169,8,5,10,5,12,5,172,9,5,1,5,1,5,1,6,1,6,3,6,178,8,6,1,6,1,6,
  	1,6,1,6,1,6,1,6,5,6,186,8,6,10,6,12,6,189,9,6,1,6,1,6,3,6,193,8,6,1,6,
  	1,6,1,6,1,6,1,6,1,6,3,6,201,8,6,1,6,3,6,204,8,6,1,6,1,6,1,6,1,6,1,6,3,
  	6,211,8,6,1,6,3,6,214,8,6,1,7,1,7,1,7,1,7,1,7,1,7,1,7,1,7,1,7,5,7,225,
  	8,7,10,7,12,7,228,9,7,1,7,1,7,1,7,1,7,1,7,1,7,1,7,1,7,3,7,238,8,7,1,8,
  	1,8,1,8,1,8,1,8,5,8,245,8,8,10,8,12,8,248,9,8,1,8,1,8,1,8,1,8,1,8,1,8,
  	1,8,1,8,3,8,258,8,8,1,9,1,9,1,9,1,9,1,9,1,9,1,9,1,9,1,9,3,9,269,8,9,1,
  	10,1,10,1,10,1,10,1,10,1,10,1,10,1,10,5,10,279,8,10,10,10,12,10,282,9,
  	10,1,10,1,10,1,11,1,11,1,11,3,11,289,8,11,1,11,1,11,1,11,1,11,1,11,5,
  	11,296,8,11,10,11,12,11,299,9,11,1,11,1,11,1,11,1,11,1,11,5,11,306,8,
  	11,10,11,12,11,309,9,11,3,11,311,8,11,3,11,313,8,11,1,12,1,12,1,12,1,
  	12,5,12,319,8,12,10,12,12,12,322,9,12,1,12,1,12,1,13,1,13,1,13,1,13,1,
  	13,1,13,1,13,1,13,1,13,3,13,335,8,13,1,14,1,14,1,14,4,14,340,8,14,11,
  	14,12,14,341,1,15,1,15,1,15,1,15,1,16,1,16,1,16,1,16,5,16,352,8,16,10,
  	16,12,16,355,9,16,1,16,1,16,1,17,1,17,1,17,1,17,5,17,363,8,17,10,17,12,
  	17,366,9,17,1,17,1,17,1,18,1,18,1,18,1,18,1,19,1,19,1,19,1,19,1,20,1,
  	20,1,20,1,20,1,20,3,20,383,8,20,1,20,1,20,1,20,1,20,1,20,1,20,3,20,391,
  	8,20,1,21,1,21,1,21,1,21,1,21,1,22,1,22,1,22,1,22,1,22,1,22,5,22,404,
  	8,22,10,22,12,22,407,9,22,1,22,1,22,1,22,1,22,1,22,3,22,414,8,22,1,22,
  	1,22,1,22,1,22,1,22,1,23,1,23,1,23,1,23,1,23,1,23,1,23,1,23,1,23,3,23,
  	430,8,23,1,24,1,24,1,24,1,24,1,24,1,24,1,24,1,24,1,24,1,24,1,24,1,24,
  	1,24,1,24,1,24,1,24,3,24,448,8,24,1,25,1,25,1,25,1,25,1,25,1,25,1,25,
  	1,25,1,26,1,26,1,26,5,26,461,8,26,10,26,12,26,464,9,26,1,27,1,27,1,27,
  	1,27,1,27,1,27,3,27,472,8,27,1,27,3,27,475,8,27,1,27,1,27,1,27,1,27,1,
  	27,1,27,1,27,5,27,484,8,27,10,27,12,27,487,9,27,1,27,1,27,3,27,491,8,
  	27,1,28,1,28,1,28,1,28,1,28,1,29,1,29,1,29,1,29,1,30,1,30,1,30,1,30,1,
  	30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,1,30,5,30,517,8,30,10,
  	30,12,30,520,9,30,1,30,1,30,1,30,1,30,1,31,1,31,1,32,1,32,1,33,1,33,1,
  	34,1,34,1,35,1,35,1,36,1,36,1,36,1,36,1,37,1,37,1,37,1,37,1,38,1,38,1,
  	39,1,39,1,40,1,40,1,41,1,41,1,41,0,0,42,0,2,4,6,8,10,12,14,16,18,20,22,
  	24,26,28,30,32,34,36,38,40,42,44,46,48,50,52,54,56,58,60,62,64,66,68,
  	70,72,74,76,78,80,82,0,9,1,0,60,61,1,0,70,71,1,0,62,63,1,0,85,86,1,0,
  	84,85,1,0,30,31,2,0,30,31,82,85,1,0,52,55,1,0,56,59,577,0,89,1,0,0,0,
  	2,105,1,0,0,0,4,107,1,0,0,0,6,133,1,0,0,0,8,153,1,0,0,0,10,157,1,0,0,
  	0,12,177,1,0,0,0,14,237,1,0,0,0,16,257,1,0,0,0,18,268,1,0,0,0,20,270,
  	1,0,0,0,22,285,1,0,0,0,24,314,1,0,0,0,26,334,1,0,0,0,28,336,1,0,0,0,30,
  	343,1,0,0,0,32,347,1,0,0,0,34,358,1,0,0,0,36,369,1,0,0,0,38,373,1,0,0,
  	0,40,377,1,0,0,0,42,392,1,0,0,0,44,397,1,0,0,0,46,420,1,0,0,0,48,431,
  	1,0,0,0,50,449,1,0,0,0,52,457,1,0,0,0,54,490,1,0,0,0,56,492,1,0,0,0,58,
  	497,1,0,0,0,60,501,1,0,0,0,62,525,1,0,0,0,64,527,1,0,0,0,66,529,1,0,0,
  	0,68,531,1,0,0,0,70,533,1,0,0,0,72,535,1,0,0,0,74,539,1,0,0,0,76,543,
  	1,0,0,0,78,545,1,0,0,0,80,547,1,0,0,0,82,549,1,0,0,0,84,85,3,2,1,0,85,
  	86,5,81,0,0,86,88,1,0,0,0,87,84,1,0,0,0,88,91,1,0,0,0,89,87,1,0,0,0,89,
  	90,1,0,0,0,90,92,1,0,0,0,91,89,1,0,0,0,92,93,5,0,0,1,93,1,1,0,0,0,94,
  	106,3,4,2,0,95,106,3,12,6,0,96,106,3,22,11,0,97,106,3,38,19,0,98,106,
  	3,40,20,0,99,106,3,46,23,0,100,106,3,48,24,0,101,106,3,50,25,0,102,106,
  	3,56,28,0,103,106,3,58,29,0,104,106,3,60,30,0,105,94,1,0,0,0,105,95,1,
  	0,0,0,105,96,1,0,0,0,105,97,1,0,0,0,105,98,1,0,0,0,105,99,1,0,0,0,105,
  	100,1,0,0,0,105,101,1,0,0,0,105,102,1,0,0,0,105,103,1,0,0,0,105,104,1,
  	0,0,0,106,3,1,0,0,0,107,128,5,1,0,0,108,109,5,7,0,0,109,110,5,72,0,0,
  	110,111,3,6,3,0,111,112,5,73,0,0,112,129,1,0,0,0,113,114,5,8,0,0,114,
  	115,5,72,0,0,115,116,3,10,5,0,116,117,5,73,0,0,117,129,1,0,0,0,118,119,
  	5,9,0,0,119,120,5,72,0,0,120,121,3,10,5,0,121,122,5,73,0,0,122,129,1,
  	0,0,0,123,124,5,10,0,0,124,125,5,72,0,0,125,126,3,8,4,0,126,127,5,73,
  	0,0,127,129,1,0,0,0,128,108,1,0,0,0,128,113,1,0,0,0,128,118,1,0,0,0,128,
  	123,1,0,0,0,129,130,1,0,0,0,130,131,5,15,0,0,131,132,3,62,31,0,132,5,
  	1,0,0,0,133,134,5,32,0,0,134,135,5,79,0,0,135,136,3,64,32,0,136,137,5,
  	78,0,0,137,138,5,33,0,0,138,139,5,79,0,0,139,140,3,68,34,0,140,145,1,
  	0,0,0,141,142,5,78,0,0,142,143,5,34,0,0,143,144,5,79,0,0,144,146,3,66,
  	33,0,145,141,1,0,0,0,145,146,1,0,0,0,146,151,1,0,0,0,147,148,5,78,0,0,
  	148,149,5,35,0,0,149,150,5,79,0,0,150,152,3,64,32,0,151,147,1,0,0,0,151,
  	152,1,0,0,0,152,7,1,0,0,0,153,154,5,32,0,0,154,155,5,79,0,0,155,156,3,
  	64,32,0,156,9,1,0,0,0,157,158,5,32,0,0,158,159,5,79,0,0,159,160,3,64,
  	32,0,160,161,5,78,0,0,161,162,5,36,0,0,162,163,5,79,0,0,163,164,5,22,
  	0,0,164,165,5,72,0,0,165,170,3,74,37,0,166,167,5,78,0,0,167,169,3,74,
  	37,0,168,166,1,0,0,0,169,172,1,0,0,0,170,168,1,0,0,0,170,171,1,0,0,0,
  	171,173,1,0,0,0,172,170,1,0,0,0,173,174,5,73,0,0,174,11,1,0,0,0,175,176,
  	5,85,0,0,176,178,5,64,0,0,177,175,1,0,0,0,177,178,1,0,0,0,178,179,1,0,
  	0,0,179,203,5,2,0,0,180,192,5,13,0,0,181,182,5,72,0,0,182,187,3,14,7,
  	0,183,184,5,78,0,0,184,186,3,14,7,0,185,183,1,0,0,0,186,189,1,0,0,0,187,
  	185,1,0,0,0,187,188,1,0,0,0,188,190,1,0,0,0,189,187,1,0,0,0,190,191,5,
  	73,0,0,191,193,1,0,0,0,192,181,1,0,0,0,192,193,1,0,0,0,193,194,1,0,0,
  	0,194,195,5,17,0,0,195,204,3,62,31,0,196,197,5,17,0,0,197,200,3,62,31,
  	0,198,199,5,18,0,0,199,201,3,16,8,0,200,198,1,0,0,0,200,201,1,0,0,0,201,
  	204,1,0,0,0,202,204,3,62,31,0,203,180,1,0,0,0,203,196,1,0,0,0,203,202,
  	1,0,0,0,204,210,1,0,0,0,205,206,5,15,0,0,206,211,3,62,31,0,207,208,5,
  	16,0,0,208,209,5,84,0,0,209,211,5,84,0,0,210,205,1,0,0,0,210,207,1,0,
  	0,0,210,211,1,0,0,0,211,213,1,0,0,0,212,214,3,20,10,0,213,212,1,0,0,0,
  	213,214,1,0,0,0,214,13,1,0,0,0,215,216,5,37,0,0,216,217,5,79,0,0,217,
  	238,5,82,0,0,218,219,5,38,0,0,219,220,5,79,0,0,220,221,5,72,0,0,221,226,
  	3,70,35,0,222,223,5,78,0,0,223,225,3,70,35,0,224,222,1,0,0,0,225,228,
  	1,0,0,0,226,224,1,0,0,0,226,227,1,0,0,0,227,229,1,0,0,0,228,226,1,0,0,
  	0,229,230,5,73,0,0,230,238,1,0,0,0,231,232,5,39,0,0,232,233,5,79,0,0,
  	233,238,3,62,31,0,234,235,5,40,0,0,235,236,5,79,0,0,236,238,5,82,0,0,
  	237,215,1,0,0,0,237,218,1,0,0,0,237,231,1,0,0,0,237,234,1,0,0,0,238,15,
  	1,0,0,0,239,240,5,28,0,0,240,241,5,72,0,0,241,246,3,18,9,0,242,243,5,
  	78,0,0,243,245,3,18,9,0,244,242,1,0,0,0,245,248,1,0,0,0,246,244,1,0,0,
  	0,246,247,1,0,0,0,247,249,1,0,0,0,248,246,1,0,0,0,249,250,5,73,0,0,250,
  	258,1,0,0,0,251,252,5,29,0,0,252,253,5,72,0,0,253,254,5,45,0,0,254,255,
  	5,79,0,0,255,256,5,84,0,0,256,258,5,73,0,0,257,239,1,0,0,0,257,251,1,
  	0,0,0,258,17,1,0,0,0,259,260,5,41,0,0,260,261,5,79,0,0,261,269,5,82,0,
  	0,262,263,5,42,0,0,263,264,5,79,0,0,264,269,5,82,0,0,265,266,5,43,0,0,
  	266,267,5,79,0,0,267,269,7,0,0,0,268,259,1,0,0,0,268,262,1,0,0,0,268,
  	265,1,0,0,0,269,19,1,0,0,0,270,271,5,21,0,0,271,272,5,27,0,0,272,273,
  	5,72,0,0,273,274,5,44,0,0,274,275,5,79,0,0,275,280,5,84,0,0,276,277,5,
  	78,0,0,277,279,3,72,36,0,278,276,1,0,0,0,279,282,1,0,0,0,280,278,1,0,
  	0,0,280,281,1,0,0,0,281,283,1,0,0,0,282,280,1,0,0,0,283,284,5,73,0,0,
  	284,21,1,0,0,0,285,286,5,3,0,0,286,288,3,62,31,0,287,289,3,24,12,0,288,
  	287,1,0,0,0,288,289,1,0,0,0,289,312,1,0,0,0,290,310,5,24,0,0,291,292,
  	5,74,0,0,292,297,3,30,15,0,293,294,5,78,0,0,294,296,3,30,15,0,295,293,
  	1,0,0,0,296,299,1,0,0,0,297,295,1,0,0,0,297,298,1,0,0,0,298,300,1,0,0,
  	0,299,297,1,0,0,0,300,301,5,75,0,0,301,311,1,0,0,0,302,307,3,30,15,0,
  	303,304,5,78,0,0,304,306,3,30,15,0,305,303,1,0,0,0,306,309,1,0,0,0,307,
  	305,1,0,0,0,307,308,1,0,0,0,308,311,1,0,0,0,309,307,1,0,0,0,310,291,1,
  	0,0,0,310,302,1,0,0,0,310,311,1,0,0,0,311,313,1,0,0,0,312,290,1,0,0,0,
  	312,313,1,0,0,0,313,23,1,0,0,0,314,315,5,72,0,0,315,320,3,26,13,0,316,
  	317,5,78,0,0,317,319,3,26,13,0,318,316,1,0,0,0,319,322,1,0,0,0,320,318,
  	1,0,0,0,320,321,1,0,0,0,321,323,1,0,0,0,322,320,1,0,0,0,323,324,5,73,
  	0,0,324,25,1,0,0,0,325,335,5,84,0,0,326,335,5,82,0,0,327,335,5,83,0,0,
  	328,335,5,30,0,0,329,335,5,31,0,0,330,335,3,32,16,0,331,335,3,34,17,0,
  	332,335,3,28,14,0,333,335,5,85,0,0,334,325,1,0,0,0,334,326,1,0,0,0,334,
  	327,1,0,0,0,334,328,1,0,0,0,334,329,1,0,0,0,334,330,1,0,0,0,334,331,1,
  	0,0,0,334,332,1,0,0,0,334,333,1,0,0,0,335,27,1,0,0,0,336,339,5,85,0,0,
  	337,338,5,80,0,0,338,340,5,85,0,0,339,337,1,0,0,0,340,341,1,0,0,0,341,
  	339,1,0,0,0,341,342,1,0,0,0,342,29,1,0,0,0,343,344,5,85,0,0,344,345,5,
  	79,0,0,345,346,3,26,13,0,346,31,1,0,0,0,347,348,5,76,0,0,348,353,3,26,
  	13,0,349,350,5,78,0,0,350,352,3,26,13,0,351,349,1,0,0,0,352,355,1,0,0,
  	0,353,351,1,0,0,0,353,354,1,0,0,0,354,356,1,0,0,0,355,353,1,0,0,0,356,
  	357,5,77,0,0,357,33,1,0,0,0,358,359,5,74,0,0,359,364,3,36,18,0,360,361,
  	5,78,0,0,361,363,3,36,18,0,362,360,1,0,0,0,363,366,1,0,0,0,364,362,1,
  	0,0,0,364,365,1,0,0,0,365,367,1,0,0,0,366,364,1,0,0,0,367,368,5,75,0,
  	0,368,35,1,0,0,0,369,370,5,84,0,0,370,371,5,79,0,0,371,372,3,26,13,0,
  	372,37,1,0,0,0,373,374,5,4,0,0,374,375,5,14,0,0,375,376,3,62,31,0,376,
  	39,1,0,0,0,377,378,5,1,0,0,378,379,5,12,0,0,379,382,5,17,0,0,380,383,
  	3,62,31,0,381,383,3,42,21,0,382,380,1,0,0,0,382,381,1,0,0,0,383,384,1,
  	0,0,0,384,385,5,15,0,0,385,390,3,62,31,0,386,387,5,72,0,0,387,388,3,44,
  	22,0,388,389,5,73,0,0,389,391,1,0,0,0,390,386,1,0,0,0,390,391,1,0,0,0,
  	391,41,1,0,0,0,392,393,5,26,0,0,393,394,5,72,0,0,394,395,5,85,0,0,395,
  	396,5,73,0,0,396,43,1,0,0,0,397,398,5,49,0,0,398,399,5,79,0,0,399,400,
  	5,72,0,0,400,405,3,78,39,0,401,402,5,78,0,0,402,404,3,78,39,0,403,401,
  	1,0,0,0,404,407,1,0,0,0,405,403,1,0,0,0,405,406,1,0,0,0,406,408,1,0,0,
  	0,407,405,1,0,0,0,408,413,5,73,0,0,409,410,5,78,0,0,410,411,5,48,0,0,
  	411,412,5,79,0,0,412,414,3,64,32,0,413,409,1,0,0,0,413,414,1,0,0,0,414,
  	415,1,0,0,0,415,416,5,78,0,0,416,417,5,50,0,0,417,418,5,79,0,0,418,419,
  	3,80,40,0,419,45,1,0,0,0,420,421,5,4,0,0,421,422,5,12,0,0,422,423,5,19,
  	0,0,423,429,3,62,31,0,424,425,5,15,0,0,425,430,3,62,31,0,426,427,5,16,
  	0,0,427,428,5,84,0,0,428,430,5,84,0,0,429,424,1,0,0,0,429,426,1,0,0,0,
  	429,430,1,0,0,0,430,47,1,0,0,0,431,432,5,1,0,0,432,433,5,13,0,0,433,434,
  	5,72,0,0,434,435,5,46,0,0,435,436,5,79,0,0,436,437,3,64,32,0,437,438,
  	5,78,0,0,438,439,5,47,0,0,439,440,5,79,0,0,440,441,3,52,26,0,441,442,
  	5,73,0,0,442,443,5,19,0,0,443,447,3,62,31,0,444,445,5,15,0,0,445,446,
  	5,21,0,0,446,448,3,82,41,0,447,444,1,0,0,0,447,448,1,0,0,0,448,49,1,0,
  	0,0,449,450,5,4,0,0,450,451,5,13,0,0,451,452,5,72,0,0,452,453,5,46,0,
  	0,453,454,5,79,0,0,454,455,3,64,32,0,455,456,5,73,0,0,456,51,1,0,0,0,
  	457,462,3,54,27,0,458,459,7,1,0,0,459,461,3,54,27,0,460,458,1,0,0,0,461,
  	464,1,0,0,0,462,460,1,0,0,0,462,463,1,0,0,0,463,53,1,0,0,0,464,462,1,
  	0,0,0,465,474,3,76,38,0,466,475,5,64,0,0,467,468,5,68,0,0,468,475,5,69,
  	0,0,469,471,5,69,0,0,470,472,5,64,0,0,471,470,1,0,0,0,471,472,1,0,0,0,
  	472,475,1,0,0,0,473,475,5,65,0,0,474,466,1,0,0,0,474,467,1,0,0,0,474,
  	469,1,0,0,0,474,473,1,0,0,0,475,476,1,0,0,0,476,477,3,76,38,0,477,491,
  	1,0,0,0,478,479,7,2,0,0,479,480,5,72,0,0,480,485,3,76,38,0,481,482,5,
  	78,0,0,482,484,3,76,38,0,483,481,1,0,0,0,484,487,1,0,0,0,485,483,1,0,
  	0,0,485,486,1,0,0,0,486,488,1,0,0,0,487,485,1,0,0,0,488,489,5,73,0,0,
  	489,491,1,0,0,0,490,465,1,0,0,0,490,478,1,0,0,0,491,55,1,0,0,0,492,493,
  	5,5,0,0,493,494,3,20,10,0,494,495,5,20,0,0,495,496,3,82,41,0,496,57,1,
  	0,0,0,497,498,5,6,0,0,498,499,5,21,0,0,499,500,3,82,41,0,500,59,1,0,0,
  	0,501,502,5,1,0,0,502,503,5,11,0,0,503,504,5,72,0,0,504,505,5,44,0,0,
  	505,506,5,79,0,0,506,507,5,84,0,0,507,508,5,78,0,0,508,509,5,51,0,0,509,
  	510,5,79,0,0,510,518,3,64,32,0,511,512,5,78,0,0,512,513,3,64,32,0,513,
  	514,5,79,0,0,514,515,3,76,38,0,515,517,1,0,0,0,516,511,1,0,0,0,517,520,
  	1,0,0,0,518,516,1,0,0,0,518,519,1,0,0,0,519,521,1,0,0,0,520,518,1,0,0,
  	0,521,522,5,73,0,0,522,523,5,15,0,0,523,524,3,62,31,0,524,61,1,0,0,0,
  	525,526,7,3,0,0,526,63,1,0,0,0,527,528,7,4,0,0,528,65,1,0,0,0,529,530,
  	7,5,0,0,530,67,1,0,0,0,531,532,5,85,0,0,532,69,1,0,0,0,533,534,5,85,0,
  	0,534,71,1,0,0,0,535,536,5,85,0,0,536,537,5,79,0,0,537,538,3,76,38,0,
  	538,73,1,0,0,0,539,540,5,85,0,0,540,541,5,79,0,0,541,542,3,68,34,0,542,
  	75,1,0,0,0,543,544,7,6,0,0,544,77,1,0,0,0,545,546,7,7,0,0,546,79,1,0,
  	0,0,547,548,7,8,0,0,548,81,1,0,0,0,549,550,5,85,0,0,550,83,1,0,0,0,41,
  	89,105,128,145,151,170,177,187,192,200,203,210,213,226,237,246,257,268,
  	280,288,297,307,310,312,320,334,341,353,364,382,390,405,413,429,447,462,
  	471,474,485,490,518
  };
  staticData->serializedATN = antlr4::atn::SerializedATNView(serializedATNSegment, sizeof(serializedATNSegment) / sizeof(serializedATNSegment[0]));

  antlr4::atn::ATNDeserializer deserializer;
  staticData->atn = deserializer.deserialize(staticData->serializedATN);

  const size_t count = staticData->atn->getNumberOfDecisions();
  staticData->decisionToDFA.reserve(count);
  for (size_t i = 0; i < count; i++) { 
    staticData->decisionToDFA.emplace_back(staticData->atn->getDecisionState(i), i);
  }
  drmscliParserStaticData = staticData.release();
}

}

DRMSCLIParser::DRMSCLIParser(TokenStream *input) : DRMSCLIParser(input, antlr4::atn::ParserATNSimulatorOptions()) {}

DRMSCLIParser::DRMSCLIParser(TokenStream *input, const antlr4::atn::ParserATNSimulatorOptions &options) : Parser(input) {
  DRMSCLIParser::initialize();
  _interpreter = new atn::ParserATNSimulator(this, *drmscliParserStaticData->atn, drmscliParserStaticData->decisionToDFA, drmscliParserStaticData->sharedContextCache, options);
}

DRMSCLIParser::~DRMSCLIParser() {
  delete _interpreter;
}

const atn::ATN& DRMSCLIParser::getATN() const {
  return *drmscliParserStaticData->atn;
}

std::string DRMSCLIParser::getGrammarFileName() const {
  return "DRMSCLI.g4";
}

const std::vector<std::string>& DRMSCLIParser::getRuleNames() const {
  return drmscliParserStaticData->ruleNames;
}

const dfa::Vocabulary& DRMSCLIParser::getVocabulary() const {
  return drmscliParserStaticData->vocabulary;
}

antlr4::atn::SerializedATNView DRMSCLIParser::getSerializedATN() const {
  return drmscliParserStaticData->serializedATN;
}


//----------------- ProgramContext ------------------------------------------------------------------

DRMSCLIParser::ProgramContext::ProgramContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ProgramContext::EOF() {
  return getToken(DRMSCLIParser::EOF, 0);
}

std::vector<DRMSCLIParser::StatementContext *> DRMSCLIParser::ProgramContext::statement() {
  return getRuleContexts<DRMSCLIParser::StatementContext>();
}

DRMSCLIParser::StatementContext* DRMSCLIParser::ProgramContext::statement(size_t i) {
  return getRuleContext<DRMSCLIParser::StatementContext>(i);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::ProgramContext::SEMI() {
  return getTokens(DRMSCLIParser::SEMI);
}

tree::TerminalNode* DRMSCLIParser::ProgramContext::SEMI(size_t i) {
  return getToken(DRMSCLIParser::SEMI, i);
}


size_t DRMSCLIParser::ProgramContext::getRuleIndex() const {
  return DRMSCLIParser::RuleProgram;
}


std::any DRMSCLIParser::ProgramContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitProgram(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ProgramContext* DRMSCLIParser::program() {
  ProgramContext *_localctx = _tracker.createInstance<ProgramContext>(_ctx, getState());
  enterRule(_localctx, 0, DRMSCLIParser::RuleProgram);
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
    setState(89);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while ((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << DRMSCLIParser::CREATE)
      | (1ULL << DRMSCLIParser::RETRIEVE)
      | (1ULL << DRMSCLIParser::UPDATE)
      | (1ULL << DRMSCLIParser::DELETE)
      | (1ULL << DRMSCLIParser::START)
      | (1ULL << DRMSCLIParser::STOP))) != 0) || _la == DRMSCLIParser::NAME) {
      setState(84);
      statement();
      setState(85);
      match(DRMSCLIParser::SEMI);
      setState(91);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(92);
    match(DRMSCLIParser::EOF);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- StatementContext ------------------------------------------------------------------

DRMSCLIParser::StatementContext::StatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

DRMSCLIParser::CreateStatementContext* DRMSCLIParser::StatementContext::createStatement() {
  return getRuleContext<DRMSCLIParser::CreateStatementContext>(0);
}

DRMSCLIParser::RetrieveStatementContext* DRMSCLIParser::StatementContext::retrieveStatement() {
  return getRuleContext<DRMSCLIParser::RetrieveStatementContext>(0);
}

DRMSCLIParser::UpdateStatementContext* DRMSCLIParser::StatementContext::updateStatement() {
  return getRuleContext<DRMSCLIParser::UpdateStatementContext>(0);
}

DRMSCLIParser::DeleteStatementContext* DRMSCLIParser::StatementContext::deleteStatement() {
  return getRuleContext<DRMSCLIParser::DeleteStatementContext>(0);
}

DRMSCLIParser::CreateSubscriptionStatementContext* DRMSCLIParser::StatementContext::createSubscriptionStatement() {
  return getRuleContext<DRMSCLIParser::CreateSubscriptionStatementContext>(0);
}

DRMSCLIParser::DeleteSubscriptionStatementContext* DRMSCLIParser::StatementContext::deleteSubscriptionStatement() {
  return getRuleContext<DRMSCLIParser::DeleteSubscriptionStatementContext>(0);
}

DRMSCLIParser::CreateDiscoveryStatementContext* DRMSCLIParser::StatementContext::createDiscoveryStatement() {
  return getRuleContext<DRMSCLIParser::CreateDiscoveryStatementContext>(0);
}

DRMSCLIParser::DeleteDiscoveryStatementContext* DRMSCLIParser::StatementContext::deleteDiscoveryStatement() {
  return getRuleContext<DRMSCLIParser::DeleteDiscoveryStatementContext>(0);
}

DRMSCLIParser::ServiceStartStatementContext* DRMSCLIParser::StatementContext::serviceStartStatement() {
  return getRuleContext<DRMSCLIParser::ServiceStartStatementContext>(0);
}

DRMSCLIParser::ServiceStopStatementContext* DRMSCLIParser::StatementContext::serviceStopStatement() {
  return getRuleContext<DRMSCLIParser::ServiceStopStatementContext>(0);
}

DRMSCLIParser::CreateResourceTreeStatementContext* DRMSCLIParser::StatementContext::createResourceTreeStatement() {
  return getRuleContext<DRMSCLIParser::CreateResourceTreeStatementContext>(0);
}


size_t DRMSCLIParser::StatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleStatement;
}


std::any DRMSCLIParser::StatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::StatementContext* DRMSCLIParser::statement() {
  StatementContext *_localctx = _tracker.createInstance<StatementContext>(_ctx, getState());
  enterRule(_localctx, 2, DRMSCLIParser::RuleStatement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(105);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 1, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(94);
      createStatement();
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(95);
      retrieveStatement();
      break;
    }

    case 3: {
      enterOuterAlt(_localctx, 3);
      setState(96);
      updateStatement();
      break;
    }

    case 4: {
      enterOuterAlt(_localctx, 4);
      setState(97);
      deleteStatement();
      break;
    }

    case 5: {
      enterOuterAlt(_localctx, 5);
      setState(98);
      createSubscriptionStatement();
      break;
    }

    case 6: {
      enterOuterAlt(_localctx, 6);
      setState(99);
      deleteSubscriptionStatement();
      break;
    }

    case 7: {
      enterOuterAlt(_localctx, 7);
      setState(100);
      createDiscoveryStatement();
      break;
    }

    case 8: {
      enterOuterAlt(_localctx, 8);
      setState(101);
      deleteDiscoveryStatement();
      break;
    }

    case 9: {
      enterOuterAlt(_localctx, 9);
      setState(102);
      serviceStartStatement();
      break;
    }

    case 10: {
      enterOuterAlt(_localctx, 10);
      setState(103);
      serviceStopStatement();
      break;
    }

    case 11: {
      enterOuterAlt(_localctx, 11);
      setState(104);
      createResourceTreeStatement();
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

//----------------- CreateStatementContext ------------------------------------------------------------------

DRMSCLIParser::CreateStatementContext::CreateStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::CreateStatementContext::CREATE() {
  return getToken(DRMSCLIParser::CREATE, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateStatementContext::TO() {
  return getToken(DRMSCLIParser::TO, 0);
}

DRMSCLIParser::ResourceIdContext* DRMSCLIParser::CreateStatementContext::resourceId() {
  return getRuleContext<DRMSCLIParser::ResourceIdContext>(0);
}

tree::TerminalNode* DRMSCLIParser::CreateStatementContext::ATTRIBUTE() {
  return getToken(DRMSCLIParser::ATTRIBUTE, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateStatementContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

DRMSCLIParser::AttributeCreateParamsContext* DRMSCLIParser::CreateStatementContext::attributeCreateParams() {
  return getRuleContext<DRMSCLIParser::AttributeCreateParamsContext>(0);
}

tree::TerminalNode* DRMSCLIParser::CreateStatementContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateStatementContext::DATA_TABLE() {
  return getToken(DRMSCLIParser::DATA_TABLE, 0);
}

DRMSCLIParser::TableCreateParamsContext* DRMSCLIParser::CreateStatementContext::tableCreateParams() {
  return getRuleContext<DRMSCLIParser::TableCreateParamsContext>(0);
}

tree::TerminalNode* DRMSCLIParser::CreateStatementContext::COMMAND() {
  return getToken(DRMSCLIParser::COMMAND, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateStatementContext::RESOURCE_OBJECT() {
  return getToken(DRMSCLIParser::RESOURCE_OBJECT, 0);
}

DRMSCLIParser::ResourceObjectCreateParamsContext* DRMSCLIParser::CreateStatementContext::resourceObjectCreateParams() {
  return getRuleContext<DRMSCLIParser::ResourceObjectCreateParamsContext>(0);
}


size_t DRMSCLIParser::CreateStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleCreateStatement;
}


std::any DRMSCLIParser::CreateStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitCreateStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::CreateStatementContext* DRMSCLIParser::createStatement() {
  CreateStatementContext *_localctx = _tracker.createInstance<CreateStatementContext>(_ctx, getState());
  enterRule(_localctx, 4, DRMSCLIParser::RuleCreateStatement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(107);
    match(DRMSCLIParser::CREATE);
    setState(128);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case DRMSCLIParser::ATTRIBUTE: {
        setState(108);
        match(DRMSCLIParser::ATTRIBUTE);
        setState(109);
        match(DRMSCLIParser::LPAREN);
        setState(110);
        attributeCreateParams();
        setState(111);
        match(DRMSCLIParser::RPAREN);
        break;
      }

      case DRMSCLIParser::DATA_TABLE: {
        setState(113);
        match(DRMSCLIParser::DATA_TABLE);
        setState(114);
        match(DRMSCLIParser::LPAREN);
        setState(115);
        tableCreateParams();
        setState(116);
        match(DRMSCLIParser::RPAREN);
        break;
      }

      case DRMSCLIParser::COMMAND: {
        setState(118);
        match(DRMSCLIParser::COMMAND);
        setState(119);
        match(DRMSCLIParser::LPAREN);
        setState(120);
        tableCreateParams();
        setState(121);
        match(DRMSCLIParser::RPAREN);
        break;
      }

      case DRMSCLIParser::RESOURCE_OBJECT: {
        setState(123);
        match(DRMSCLIParser::RESOURCE_OBJECT);
        setState(124);
        match(DRMSCLIParser::LPAREN);
        setState(125);
        resourceObjectCreateParams();
        setState(126);
        match(DRMSCLIParser::RPAREN);
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    setState(130);
    match(DRMSCLIParser::TO);
    setState(131);
    resourceId();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- AttributeCreateParamsContext ------------------------------------------------------------------

DRMSCLIParser::AttributeCreateParamsContext::AttributeCreateParamsContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::AttributeCreateParamsContext::RESOURCE_NAME() {
  return getToken(DRMSCLIParser::RESOURCE_NAME, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::AttributeCreateParamsContext::COLON() {
  return getTokens(DRMSCLIParser::COLON);
}

tree::TerminalNode* DRMSCLIParser::AttributeCreateParamsContext::COLON(size_t i) {
  return getToken(DRMSCLIParser::COLON, i);
}

std::vector<DRMSCLIParser::StringValContext *> DRMSCLIParser::AttributeCreateParamsContext::stringVal() {
  return getRuleContexts<DRMSCLIParser::StringValContext>();
}

DRMSCLIParser::StringValContext* DRMSCLIParser::AttributeCreateParamsContext::stringVal(size_t i) {
  return getRuleContext<DRMSCLIParser::StringValContext>(i);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::AttributeCreateParamsContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::AttributeCreateParamsContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}

tree::TerminalNode* DRMSCLIParser::AttributeCreateParamsContext::TYPE() {
  return getToken(DRMSCLIParser::TYPE, 0);
}

DRMSCLIParser::DataTypeContext* DRMSCLIParser::AttributeCreateParamsContext::dataType() {
  return getRuleContext<DRMSCLIParser::DataTypeContext>(0);
}

tree::TerminalNode* DRMSCLIParser::AttributeCreateParamsContext::READ_ONLY() {
  return getToken(DRMSCLIParser::READ_ONLY, 0);
}

DRMSCLIParser::BoolValContext* DRMSCLIParser::AttributeCreateParamsContext::boolVal() {
  return getRuleContext<DRMSCLIParser::BoolValContext>(0);
}

tree::TerminalNode* DRMSCLIParser::AttributeCreateParamsContext::DATA() {
  return getToken(DRMSCLIParser::DATA, 0);
}


size_t DRMSCLIParser::AttributeCreateParamsContext::getRuleIndex() const {
  return DRMSCLIParser::RuleAttributeCreateParams;
}


std::any DRMSCLIParser::AttributeCreateParamsContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitAttributeCreateParams(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::AttributeCreateParamsContext* DRMSCLIParser::attributeCreateParams() {
  AttributeCreateParamsContext *_localctx = _tracker.createInstance<AttributeCreateParamsContext>(_ctx, getState());
  enterRule(_localctx, 6, DRMSCLIParser::RuleAttributeCreateParams);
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
    setState(133);
    match(DRMSCLIParser::RESOURCE_NAME);
    setState(134);
    match(DRMSCLIParser::COLON);
    setState(135);
    stringVal();

    setState(136);
    match(DRMSCLIParser::COMMA);
    setState(137);
    match(DRMSCLIParser::TYPE);
    setState(138);
    match(DRMSCLIParser::COLON);
    setState(139);
    dataType();
    setState(145);
    _errHandler->sync(this);

    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 3, _ctx)) {
    case 1: {
      setState(141);
      match(DRMSCLIParser::COMMA);
      setState(142);
      match(DRMSCLIParser::READ_ONLY);
      setState(143);
      match(DRMSCLIParser::COLON);
      setState(144);
      boolVal();
      break;
    }

    default:
      break;
    }
    setState(151);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == DRMSCLIParser::COMMA) {
      setState(147);
      match(DRMSCLIParser::COMMA);
      setState(148);
      match(DRMSCLIParser::DATA);
      setState(149);
      match(DRMSCLIParser::COLON);
      setState(150);
      stringVal();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ResourceObjectCreateParamsContext ------------------------------------------------------------------

DRMSCLIParser::ResourceObjectCreateParamsContext::ResourceObjectCreateParamsContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ResourceObjectCreateParamsContext::RESOURCE_NAME() {
  return getToken(DRMSCLIParser::RESOURCE_NAME, 0);
}

tree::TerminalNode* DRMSCLIParser::ResourceObjectCreateParamsContext::COLON() {
  return getToken(DRMSCLIParser::COLON, 0);
}

DRMSCLIParser::StringValContext* DRMSCLIParser::ResourceObjectCreateParamsContext::stringVal() {
  return getRuleContext<DRMSCLIParser::StringValContext>(0);
}


size_t DRMSCLIParser::ResourceObjectCreateParamsContext::getRuleIndex() const {
  return DRMSCLIParser::RuleResourceObjectCreateParams;
}


std::any DRMSCLIParser::ResourceObjectCreateParamsContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitResourceObjectCreateParams(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ResourceObjectCreateParamsContext* DRMSCLIParser::resourceObjectCreateParams() {
  ResourceObjectCreateParamsContext *_localctx = _tracker.createInstance<ResourceObjectCreateParamsContext>(_ctx, getState());
  enterRule(_localctx, 8, DRMSCLIParser::RuleResourceObjectCreateParams);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(153);
    match(DRMSCLIParser::RESOURCE_NAME);
    setState(154);
    match(DRMSCLIParser::COLON);
    setState(155);
    stringVal();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- TableCreateParamsContext ------------------------------------------------------------------

DRMSCLIParser::TableCreateParamsContext::TableCreateParamsContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::TableCreateParamsContext::RESOURCE_NAME() {
  return getToken(DRMSCLIParser::RESOURCE_NAME, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::TableCreateParamsContext::COLON() {
  return getTokens(DRMSCLIParser::COLON);
}

tree::TerminalNode* DRMSCLIParser::TableCreateParamsContext::COLON(size_t i) {
  return getToken(DRMSCLIParser::COLON, i);
}

DRMSCLIParser::StringValContext* DRMSCLIParser::TableCreateParamsContext::stringVal() {
  return getRuleContext<DRMSCLIParser::StringValContext>(0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::TableCreateParamsContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::TableCreateParamsContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}

tree::TerminalNode* DRMSCLIParser::TableCreateParamsContext::COLUMNS_COLON() {
  return getToken(DRMSCLIParser::COLUMNS_COLON, 0);
}

tree::TerminalNode* DRMSCLIParser::TableCreateParamsContext::COLUMNS() {
  return getToken(DRMSCLIParser::COLUMNS, 0);
}

tree::TerminalNode* DRMSCLIParser::TableCreateParamsContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

std::vector<DRMSCLIParser::KeyTypePairContext *> DRMSCLIParser::TableCreateParamsContext::keyTypePair() {
  return getRuleContexts<DRMSCLIParser::KeyTypePairContext>();
}

DRMSCLIParser::KeyTypePairContext* DRMSCLIParser::TableCreateParamsContext::keyTypePair(size_t i) {
  return getRuleContext<DRMSCLIParser::KeyTypePairContext>(i);
}

tree::TerminalNode* DRMSCLIParser::TableCreateParamsContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}


size_t DRMSCLIParser::TableCreateParamsContext::getRuleIndex() const {
  return DRMSCLIParser::RuleTableCreateParams;
}


std::any DRMSCLIParser::TableCreateParamsContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitTableCreateParams(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::TableCreateParamsContext* DRMSCLIParser::tableCreateParams() {
  TableCreateParamsContext *_localctx = _tracker.createInstance<TableCreateParamsContext>(_ctx, getState());
  enterRule(_localctx, 10, DRMSCLIParser::RuleTableCreateParams);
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
    setState(157);
    match(DRMSCLIParser::RESOURCE_NAME);
    setState(158);
    match(DRMSCLIParser::COLON);
    setState(159);
    stringVal();
    setState(160);
    match(DRMSCLIParser::COMMA);
    setState(161);
    match(DRMSCLIParser::COLUMNS_COLON);
    setState(162);
    match(DRMSCLIParser::COLON);
    setState(163);
    match(DRMSCLIParser::COLUMNS);
    setState(164);
    match(DRMSCLIParser::LPAREN);
    setState(165);
    keyTypePair();
    setState(170);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == DRMSCLIParser::COMMA) {
      setState(166);
      match(DRMSCLIParser::COMMA);
      setState(167);
      keyTypePair();
      setState(172);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(173);
    match(DRMSCLIParser::RPAREN);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- RetrieveStatementContext ------------------------------------------------------------------

DRMSCLIParser::RetrieveStatementContext::RetrieveStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::RETRIEVE() {
  return getToken(DRMSCLIParser::RETRIEVE, 0);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::DISCOVERY() {
  return getToken(DRMSCLIParser::DISCOVERY, 0);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::FROM() {
  return getToken(DRMSCLIParser::FROM, 0);
}

std::vector<DRMSCLIParser::ResourceIdContext *> DRMSCLIParser::RetrieveStatementContext::resourceId() {
  return getRuleContexts<DRMSCLIParser::ResourceIdContext>();
}

DRMSCLIParser::ResourceIdContext* DRMSCLIParser::RetrieveStatementContext::resourceId(size_t i) {
  return getRuleContext<DRMSCLIParser::ResourceIdContext>(i);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::EQ() {
  return getToken(DRMSCLIParser::EQ, 0);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::TO() {
  return getToken(DRMSCLIParser::TO, 0);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::TO_CACHE() {
  return getToken(DRMSCLIParser::TO_CACHE, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::RetrieveStatementContext::STRING() {
  return getTokens(DRMSCLIParser::STRING);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::STRING(size_t i) {
  return getToken(DRMSCLIParser::STRING, i);
}

DRMSCLIParser::ServiceCallingStatementContext* DRMSCLIParser::RetrieveStatementContext::serviceCallingStatement() {
  return getRuleContext<DRMSCLIParser::ServiceCallingStatementContext>(0);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

std::vector<DRMSCLIParser::DiscoveryArgContext *> DRMSCLIParser::RetrieveStatementContext::discoveryArg() {
  return getRuleContexts<DRMSCLIParser::DiscoveryArgContext>();
}

DRMSCLIParser::DiscoveryArgContext* DRMSCLIParser::RetrieveStatementContext::discoveryArg(size_t i) {
  return getRuleContext<DRMSCLIParser::DiscoveryArgContext>(i);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::WHERE() {
  return getToken(DRMSCLIParser::WHERE, 0);
}

DRMSCLIParser::PaginationParamsContext* DRMSCLIParser::RetrieveStatementContext::paginationParams() {
  return getRuleContext<DRMSCLIParser::PaginationParamsContext>(0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::RetrieveStatementContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::RetrieveStatementContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}


size_t DRMSCLIParser::RetrieveStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleRetrieveStatement;
}


std::any DRMSCLIParser::RetrieveStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitRetrieveStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::RetrieveStatementContext* DRMSCLIParser::retrieveStatement() {
  RetrieveStatementContext *_localctx = _tracker.createInstance<RetrieveStatementContext>(_ctx, getState());
  enterRule(_localctx, 12, DRMSCLIParser::RuleRetrieveStatement);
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
    setState(177);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == DRMSCLIParser::NAME) {
      setState(175);
      match(DRMSCLIParser::NAME);
      setState(176);
      match(DRMSCLIParser::EQ);
    }
    setState(179);
    match(DRMSCLIParser::RETRIEVE);
    setState(203);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case DRMSCLIParser::DISCOVERY: {
        setState(180);
        match(DRMSCLIParser::DISCOVERY);
        setState(192);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == DRMSCLIParser::LPAREN) {
          setState(181);
          match(DRMSCLIParser::LPAREN);
          setState(182);
          discoveryArg();
          setState(187);
          _errHandler->sync(this);
          _la = _input->LA(1);
          while (_la == DRMSCLIParser::COMMA) {
            setState(183);
            match(DRMSCLIParser::COMMA);
            setState(184);
            discoveryArg();
            setState(189);
            _errHandler->sync(this);
            _la = _input->LA(1);
          }
          setState(190);
          match(DRMSCLIParser::RPAREN);
        }
        setState(194);
        match(DRMSCLIParser::FROM);
        setState(195);
        resourceId();
        break;
      }

      case DRMSCLIParser::FROM: {
        setState(196);
        match(DRMSCLIParser::FROM);
        setState(197);
        resourceId();
        setState(200);
        _errHandler->sync(this);

        _la = _input->LA(1);
        if (_la == DRMSCLIParser::WHERE) {
          setState(198);
          match(DRMSCLIParser::WHERE);
          setState(199);
          paginationParams();
        }
        break;
      }

      case DRMSCLIParser::NAME:
      case DRMSCLIParser::RESOURCE_ID: {
        setState(202);
        resourceId();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    setState(210);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case DRMSCLIParser::TO: {
        setState(205);
        match(DRMSCLIParser::TO);
        setState(206);
        resourceId();
        break;
      }

      case DRMSCLIParser::TO_CACHE: {
        setState(207);
        match(DRMSCLIParser::TO_CACHE);
        setState(208);
        match(DRMSCLIParser::STRING);
        setState(209);
        match(DRMSCLIParser::STRING);
        break;
      }

      case DRMSCLIParser::SERVICE:
      case DRMSCLIParser::SEMI: {
        break;
      }

    default:
      break;
    }
    setState(213);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == DRMSCLIParser::SERVICE) {
      setState(212);
      serviceCallingStatement();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- DiscoveryArgContext ------------------------------------------------------------------

DRMSCLIParser::DiscoveryArgContext::DiscoveryArgContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::DiscoveryArgContext::DEPTH() {
  return getToken(DRMSCLIParser::DEPTH, 0);
}

tree::TerminalNode* DRMSCLIParser::DiscoveryArgContext::COLON() {
  return getToken(DRMSCLIParser::COLON, 0);
}

tree::TerminalNode* DRMSCLIParser::DiscoveryArgContext::INTEGER() {
  return getToken(DRMSCLIParser::INTEGER, 0);
}

tree::TerminalNode* DRMSCLIParser::DiscoveryArgContext::RESOURCE_TYPES_LPAREN() {
  return getToken(DRMSCLIParser::RESOURCE_TYPES_LPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::DiscoveryArgContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

std::vector<DRMSCLIParser::ResourceTypeNameContext *> DRMSCLIParser::DiscoveryArgContext::resourceTypeName() {
  return getRuleContexts<DRMSCLIParser::ResourceTypeNameContext>();
}

DRMSCLIParser::ResourceTypeNameContext* DRMSCLIParser::DiscoveryArgContext::resourceTypeName(size_t i) {
  return getRuleContext<DRMSCLIParser::ResourceTypeNameContext>(i);
}

tree::TerminalNode* DRMSCLIParser::DiscoveryArgContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::DiscoveryArgContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::DiscoveryArgContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}

tree::TerminalNode* DRMSCLIParser::DiscoveryArgContext::EXCLUSION() {
  return getToken(DRMSCLIParser::EXCLUSION, 0);
}

DRMSCLIParser::ResourceIdContext* DRMSCLIParser::DiscoveryArgContext::resourceId() {
  return getRuleContext<DRMSCLIParser::ResourceIdContext>(0);
}

tree::TerminalNode* DRMSCLIParser::DiscoveryArgContext::LIMIT() {
  return getToken(DRMSCLIParser::LIMIT, 0);
}


size_t DRMSCLIParser::DiscoveryArgContext::getRuleIndex() const {
  return DRMSCLIParser::RuleDiscoveryArg;
}


std::any DRMSCLIParser::DiscoveryArgContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitDiscoveryArg(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::DiscoveryArgContext* DRMSCLIParser::discoveryArg() {
  DiscoveryArgContext *_localctx = _tracker.createInstance<DiscoveryArgContext>(_ctx, getState());
  enterRule(_localctx, 14, DRMSCLIParser::RuleDiscoveryArg);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(237);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case DRMSCLIParser::DEPTH: {
        enterOuterAlt(_localctx, 1);
        setState(215);
        match(DRMSCLIParser::DEPTH);
        setState(216);
        match(DRMSCLIParser::COLON);
        setState(217);
        match(DRMSCLIParser::INTEGER);
        break;
      }

      case DRMSCLIParser::RESOURCE_TYPES_LPAREN: {
        enterOuterAlt(_localctx, 2);
        setState(218);
        match(DRMSCLIParser::RESOURCE_TYPES_LPAREN);
        setState(219);
        match(DRMSCLIParser::COLON);
        setState(220);
        match(DRMSCLIParser::LPAREN);
        setState(221);
        resourceTypeName();
        setState(226);
        _errHandler->sync(this);
        _la = _input->LA(1);
        while (_la == DRMSCLIParser::COMMA) {
          setState(222);
          match(DRMSCLIParser::COMMA);
          setState(223);
          resourceTypeName();
          setState(228);
          _errHandler->sync(this);
          _la = _input->LA(1);
        }
        setState(229);
        match(DRMSCLIParser::RPAREN);
        break;
      }

      case DRMSCLIParser::EXCLUSION: {
        enterOuterAlt(_localctx, 3);
        setState(231);
        match(DRMSCLIParser::EXCLUSION);
        setState(232);
        match(DRMSCLIParser::COLON);
        setState(233);
        resourceId();
        break;
      }

      case DRMSCLIParser::LIMIT: {
        enterOuterAlt(_localctx, 4);
        setState(234);
        match(DRMSCLIParser::LIMIT);
        setState(235);
        match(DRMSCLIParser::COLON);
        setState(236);
        match(DRMSCLIParser::INTEGER);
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

//----------------- PaginationParamsContext ------------------------------------------------------------------

DRMSCLIParser::PaginationParamsContext::PaginationParamsContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::PaginationParamsContext::PAGINATION() {
  return getToken(DRMSCLIParser::PAGINATION, 0);
}

tree::TerminalNode* DRMSCLIParser::PaginationParamsContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

std::vector<DRMSCLIParser::PaginationArgContext *> DRMSCLIParser::PaginationParamsContext::paginationArg() {
  return getRuleContexts<DRMSCLIParser::PaginationArgContext>();
}

DRMSCLIParser::PaginationArgContext* DRMSCLIParser::PaginationParamsContext::paginationArg(size_t i) {
  return getRuleContext<DRMSCLIParser::PaginationArgContext>(i);
}

tree::TerminalNode* DRMSCLIParser::PaginationParamsContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::PaginationParamsContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::PaginationParamsContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}

tree::TerminalNode* DRMSCLIParser::PaginationParamsContext::SQLRETRIEVE() {
  return getToken(DRMSCLIParser::SQLRETRIEVE, 0);
}

tree::TerminalNode* DRMSCLIParser::PaginationParamsContext::SQL_CMD() {
  return getToken(DRMSCLIParser::SQL_CMD, 0);
}

tree::TerminalNode* DRMSCLIParser::PaginationParamsContext::COLON() {
  return getToken(DRMSCLIParser::COLON, 0);
}

tree::TerminalNode* DRMSCLIParser::PaginationParamsContext::STRING() {
  return getToken(DRMSCLIParser::STRING, 0);
}


size_t DRMSCLIParser::PaginationParamsContext::getRuleIndex() const {
  return DRMSCLIParser::RulePaginationParams;
}


std::any DRMSCLIParser::PaginationParamsContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitPaginationParams(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::PaginationParamsContext* DRMSCLIParser::paginationParams() {
  PaginationParamsContext *_localctx = _tracker.createInstance<PaginationParamsContext>(_ctx, getState());
  enterRule(_localctx, 16, DRMSCLIParser::RulePaginationParams);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(257);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case DRMSCLIParser::PAGINATION: {
        enterOuterAlt(_localctx, 1);
        setState(239);
        match(DRMSCLIParser::PAGINATION);
        setState(240);
        match(DRMSCLIParser::LPAREN);
        setState(241);
        paginationArg();
        setState(246);
        _errHandler->sync(this);
        _la = _input->LA(1);
        while (_la == DRMSCLIParser::COMMA) {
          setState(242);
          match(DRMSCLIParser::COMMA);
          setState(243);
          paginationArg();
          setState(248);
          _errHandler->sync(this);
          _la = _input->LA(1);
        }
        setState(249);
        match(DRMSCLIParser::RPAREN);
        break;
      }

      case DRMSCLIParser::SQLRETRIEVE: {
        enterOuterAlt(_localctx, 2);
        setState(251);
        match(DRMSCLIParser::SQLRETRIEVE);
        setState(252);
        match(DRMSCLIParser::LPAREN);
        setState(253);
        match(DRMSCLIParser::SQL_CMD);
        setState(254);
        match(DRMSCLIParser::COLON);
        setState(255);
        match(DRMSCLIParser::STRING);
        setState(256);
        match(DRMSCLIParser::RPAREN);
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

//----------------- PaginationArgContext ------------------------------------------------------------------

DRMSCLIParser::PaginationArgContext::PaginationArgContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::PaginationArgContext::OFFSET() {
  return getToken(DRMSCLIParser::OFFSET, 0);
}

tree::TerminalNode* DRMSCLIParser::PaginationArgContext::COLON() {
  return getToken(DRMSCLIParser::COLON, 0);
}

tree::TerminalNode* DRMSCLIParser::PaginationArgContext::INTEGER() {
  return getToken(DRMSCLIParser::INTEGER, 0);
}

tree::TerminalNode* DRMSCLIParser::PaginationArgContext::LENGTHEN() {
  return getToken(DRMSCLIParser::LENGTHEN, 0);
}

tree::TerminalNode* DRMSCLIParser::PaginationArgContext::ORDER() {
  return getToken(DRMSCLIParser::ORDER, 0);
}

tree::TerminalNode* DRMSCLIParser::PaginationArgContext::DESCENDING() {
  return getToken(DRMSCLIParser::DESCENDING, 0);
}

tree::TerminalNode* DRMSCLIParser::PaginationArgContext::ASCENDING() {
  return getToken(DRMSCLIParser::ASCENDING, 0);
}


size_t DRMSCLIParser::PaginationArgContext::getRuleIndex() const {
  return DRMSCLIParser::RulePaginationArg;
}


std::any DRMSCLIParser::PaginationArgContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitPaginationArg(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::PaginationArgContext* DRMSCLIParser::paginationArg() {
  PaginationArgContext *_localctx = _tracker.createInstance<PaginationArgContext>(_ctx, getState());
  enterRule(_localctx, 18, DRMSCLIParser::RulePaginationArg);
  size_t _la = 0;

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
      case DRMSCLIParser::OFFSET: {
        enterOuterAlt(_localctx, 1);
        setState(259);
        match(DRMSCLIParser::OFFSET);
        setState(260);
        match(DRMSCLIParser::COLON);
        setState(261);
        match(DRMSCLIParser::INTEGER);
        break;
      }

      case DRMSCLIParser::LENGTHEN: {
        enterOuterAlt(_localctx, 2);
        setState(262);
        match(DRMSCLIParser::LENGTHEN);
        setState(263);
        match(DRMSCLIParser::COLON);
        setState(264);
        match(DRMSCLIParser::INTEGER);
        break;
      }

      case DRMSCLIParser::ORDER: {
        enterOuterAlt(_localctx, 3);
        setState(265);
        match(DRMSCLIParser::ORDER);
        setState(266);
        match(DRMSCLIParser::COLON);
        setState(267);
        _la = _input->LA(1);
        if (!(_la == DRMSCLIParser::DESCENDING

        || _la == DRMSCLIParser::ASCENDING)) {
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

//----------------- ServiceCallingStatementContext ------------------------------------------------------------------

DRMSCLIParser::ServiceCallingStatementContext::ServiceCallingStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ServiceCallingStatementContext::SERVICE() {
  return getToken(DRMSCLIParser::SERVICE, 0);
}

tree::TerminalNode* DRMSCLIParser::ServiceCallingStatementContext::BASIC_SERVICE() {
  return getToken(DRMSCLIParser::BASIC_SERVICE, 0);
}

tree::TerminalNode* DRMSCLIParser::ServiceCallingStatementContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::ServiceCallingStatementContext::PATH() {
  return getToken(DRMSCLIParser::PATH, 0);
}

tree::TerminalNode* DRMSCLIParser::ServiceCallingStatementContext::COLON() {
  return getToken(DRMSCLIParser::COLON, 0);
}

tree::TerminalNode* DRMSCLIParser::ServiceCallingStatementContext::STRING() {
  return getToken(DRMSCLIParser::STRING, 0);
}

tree::TerminalNode* DRMSCLIParser::ServiceCallingStatementContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::ServiceCallingStatementContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::ServiceCallingStatementContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}

std::vector<DRMSCLIParser::ParamsPairContext *> DRMSCLIParser::ServiceCallingStatementContext::paramsPair() {
  return getRuleContexts<DRMSCLIParser::ParamsPairContext>();
}

DRMSCLIParser::ParamsPairContext* DRMSCLIParser::ServiceCallingStatementContext::paramsPair(size_t i) {
  return getRuleContext<DRMSCLIParser::ParamsPairContext>(i);
}


size_t DRMSCLIParser::ServiceCallingStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleServiceCallingStatement;
}


std::any DRMSCLIParser::ServiceCallingStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitServiceCallingStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ServiceCallingStatementContext* DRMSCLIParser::serviceCallingStatement() {
  ServiceCallingStatementContext *_localctx = _tracker.createInstance<ServiceCallingStatementContext>(_ctx, getState());
  enterRule(_localctx, 20, DRMSCLIParser::RuleServiceCallingStatement);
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
    match(DRMSCLIParser::SERVICE);
    setState(271);
    match(DRMSCLIParser::BASIC_SERVICE);
    setState(272);
    match(DRMSCLIParser::LPAREN);
    setState(273);
    match(DRMSCLIParser::PATH);
    setState(274);
    match(DRMSCLIParser::COLON);
    setState(275);
    match(DRMSCLIParser::STRING);
    setState(280);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == DRMSCLIParser::COMMA) {
      setState(276);
      match(DRMSCLIParser::COMMA);
      setState(277);
      paramsPair();
      setState(282);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(283);
    match(DRMSCLIParser::RPAREN);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- UpdateStatementContext ------------------------------------------------------------------

DRMSCLIParser::UpdateStatementContext::UpdateStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::UpdateStatementContext::UPDATE() {
  return getToken(DRMSCLIParser::UPDATE, 0);
}

DRMSCLIParser::ResourceIdContext* DRMSCLIParser::UpdateStatementContext::resourceId() {
  return getRuleContext<DRMSCLIParser::ResourceIdContext>(0);
}

DRMSCLIParser::CmdArgsContext* DRMSCLIParser::UpdateStatementContext::cmdArgs() {
  return getRuleContext<DRMSCLIParser::CmdArgsContext>(0);
}

tree::TerminalNode* DRMSCLIParser::UpdateStatementContext::WITH_KW() {
  return getToken(DRMSCLIParser::WITH_KW, 0);
}

tree::TerminalNode* DRMSCLIParser::UpdateStatementContext::LBRACE() {
  return getToken(DRMSCLIParser::LBRACE, 0);
}

tree::TerminalNode* DRMSCLIParser::UpdateStatementContext::RBRACE() {
  return getToken(DRMSCLIParser::RBRACE, 0);
}

std::vector<DRMSCLIParser::NamedValueContext *> DRMSCLIParser::UpdateStatementContext::namedValue() {
  return getRuleContexts<DRMSCLIParser::NamedValueContext>();
}

DRMSCLIParser::NamedValueContext* DRMSCLIParser::UpdateStatementContext::namedValue(size_t i) {
  return getRuleContext<DRMSCLIParser::NamedValueContext>(i);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::UpdateStatementContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::UpdateStatementContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}


size_t DRMSCLIParser::UpdateStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleUpdateStatement;
}


std::any DRMSCLIParser::UpdateStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitUpdateStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::UpdateStatementContext* DRMSCLIParser::updateStatement() {
  UpdateStatementContext *_localctx = _tracker.createInstance<UpdateStatementContext>(_ctx, getState());
  enterRule(_localctx, 22, DRMSCLIParser::RuleUpdateStatement);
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
    setState(285);
    match(DRMSCLIParser::UPDATE);
    setState(286);
    resourceId();
    setState(288);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == DRMSCLIParser::LPAREN) {
      setState(287);
      cmdArgs();
    }
    setState(312);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == DRMSCLIParser::WITH_KW) {
      setState(290);
      match(DRMSCLIParser::WITH_KW);
      setState(310);
      _errHandler->sync(this);
      switch (_input->LA(1)) {
        case DRMSCLIParser::LBRACE: {
          setState(291);
          match(DRMSCLIParser::LBRACE);

          setState(292);
          namedValue();
          setState(297);
          _errHandler->sync(this);
          _la = _input->LA(1);
          while (_la == DRMSCLIParser::COMMA) {
            setState(293);
            match(DRMSCLIParser::COMMA);
            setState(294);
            namedValue();
            setState(299);
            _errHandler->sync(this);
            _la = _input->LA(1);
          }
          setState(300);
          match(DRMSCLIParser::RBRACE);
          break;
        }

        case DRMSCLIParser::NAME: {
          setState(302);
          namedValue();
          setState(307);
          _errHandler->sync(this);
          _la = _input->LA(1);
          while (_la == DRMSCLIParser::COMMA) {
            setState(303);
            match(DRMSCLIParser::COMMA);
            setState(304);
            namedValue();
            setState(309);
            _errHandler->sync(this);
            _la = _input->LA(1);
          }
          break;
        }

        case DRMSCLIParser::SEMI: {
          break;
        }

      default:
        break;
      }
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- CmdArgsContext ------------------------------------------------------------------

DRMSCLIParser::CmdArgsContext::CmdArgsContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::CmdArgsContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

std::vector<DRMSCLIParser::LiteralValueContext *> DRMSCLIParser::CmdArgsContext::literalValue() {
  return getRuleContexts<DRMSCLIParser::LiteralValueContext>();
}

DRMSCLIParser::LiteralValueContext* DRMSCLIParser::CmdArgsContext::literalValue(size_t i) {
  return getRuleContext<DRMSCLIParser::LiteralValueContext>(i);
}

tree::TerminalNode* DRMSCLIParser::CmdArgsContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::CmdArgsContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::CmdArgsContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}


size_t DRMSCLIParser::CmdArgsContext::getRuleIndex() const {
  return DRMSCLIParser::RuleCmdArgs;
}


std::any DRMSCLIParser::CmdArgsContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitCmdArgs(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::CmdArgsContext* DRMSCLIParser::cmdArgs() {
  CmdArgsContext *_localctx = _tracker.createInstance<CmdArgsContext>(_ctx, getState());
  enterRule(_localctx, 24, DRMSCLIParser::RuleCmdArgs);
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
    match(DRMSCLIParser::LPAREN);
    setState(315);
    literalValue();
    setState(320);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == DRMSCLIParser::COMMA) {
      setState(316);
      match(DRMSCLIParser::COMMA);
      setState(317);
      literalValue();
      setState(322);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(323);
    match(DRMSCLIParser::RPAREN);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- LiteralValueContext ------------------------------------------------------------------

DRMSCLIParser::LiteralValueContext::LiteralValueContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::LiteralValueContext::STRING() {
  return getToken(DRMSCLIParser::STRING, 0);
}

tree::TerminalNode* DRMSCLIParser::LiteralValueContext::INTEGER() {
  return getToken(DRMSCLIParser::INTEGER, 0);
}

tree::TerminalNode* DRMSCLIParser::LiteralValueContext::FLOAT() {
  return getToken(DRMSCLIParser::FLOAT, 0);
}

tree::TerminalNode* DRMSCLIParser::LiteralValueContext::TRUE_VAL() {
  return getToken(DRMSCLIParser::TRUE_VAL, 0);
}

tree::TerminalNode* DRMSCLIParser::LiteralValueContext::FALSE_VAL() {
  return getToken(DRMSCLIParser::FALSE_VAL, 0);
}

DRMSCLIParser::ArrayLiteralContext* DRMSCLIParser::LiteralValueContext::arrayLiteral() {
  return getRuleContext<DRMSCLIParser::ArrayLiteralContext>(0);
}

DRMSCLIParser::JsonObjectContext* DRMSCLIParser::LiteralValueContext::jsonObject() {
  return getRuleContext<DRMSCLIParser::JsonObjectContext>(0);
}

DRMSCLIParser::DotNameContext* DRMSCLIParser::LiteralValueContext::dotName() {
  return getRuleContext<DRMSCLIParser::DotNameContext>(0);
}

tree::TerminalNode* DRMSCLIParser::LiteralValueContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}


size_t DRMSCLIParser::LiteralValueContext::getRuleIndex() const {
  return DRMSCLIParser::RuleLiteralValue;
}


std::any DRMSCLIParser::LiteralValueContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitLiteralValue(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::LiteralValueContext* DRMSCLIParser::literalValue() {
  LiteralValueContext *_localctx = _tracker.createInstance<LiteralValueContext>(_ctx, getState());
  enterRule(_localctx, 26, DRMSCLIParser::RuleLiteralValue);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(334);
    _errHandler->sync(this);
    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 25, _ctx)) {
    case 1: {
      enterOuterAlt(_localctx, 1);
      setState(325);
      match(DRMSCLIParser::STRING);
      break;
    }

    case 2: {
      enterOuterAlt(_localctx, 2);
      setState(326);
      match(DRMSCLIParser::INTEGER);
      break;
    }

    case 3: {
      enterOuterAlt(_localctx, 3);
      setState(327);
      match(DRMSCLIParser::FLOAT);
      break;
    }

    case 4: {
      enterOuterAlt(_localctx, 4);
      setState(328);
      match(DRMSCLIParser::TRUE_VAL);
      break;
    }

    case 5: {
      enterOuterAlt(_localctx, 5);
      setState(329);
      match(DRMSCLIParser::FALSE_VAL);
      break;
    }

    case 6: {
      enterOuterAlt(_localctx, 6);
      setState(330);
      arrayLiteral();
      break;
    }

    case 7: {
      enterOuterAlt(_localctx, 7);
      setState(331);
      jsonObject();
      break;
    }

    case 8: {
      enterOuterAlt(_localctx, 8);
      setState(332);
      dotName();
      break;
    }

    case 9: {
      enterOuterAlt(_localctx, 9);
      setState(333);
      match(DRMSCLIParser::NAME);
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

//----------------- DotNameContext ------------------------------------------------------------------

DRMSCLIParser::DotNameContext::DotNameContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<tree::TerminalNode *> DRMSCLIParser::DotNameContext::NAME() {
  return getTokens(DRMSCLIParser::NAME);
}

tree::TerminalNode* DRMSCLIParser::DotNameContext::NAME(size_t i) {
  return getToken(DRMSCLIParser::NAME, i);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::DotNameContext::DOT() {
  return getTokens(DRMSCLIParser::DOT);
}

tree::TerminalNode* DRMSCLIParser::DotNameContext::DOT(size_t i) {
  return getToken(DRMSCLIParser::DOT, i);
}


size_t DRMSCLIParser::DotNameContext::getRuleIndex() const {
  return DRMSCLIParser::RuleDotName;
}


std::any DRMSCLIParser::DotNameContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitDotName(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::DotNameContext* DRMSCLIParser::dotName() {
  DotNameContext *_localctx = _tracker.createInstance<DotNameContext>(_ctx, getState());
  enterRule(_localctx, 28, DRMSCLIParser::RuleDotName);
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
    setState(336);
    match(DRMSCLIParser::NAME);
    setState(339); 
    _errHandler->sync(this);
    _la = _input->LA(1);
    do {
      setState(337);
      match(DRMSCLIParser::DOT);
      setState(338);
      match(DRMSCLIParser::NAME);
      setState(341); 
      _errHandler->sync(this);
      _la = _input->LA(1);
    } while (_la == DRMSCLIParser::DOT);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- NamedValueContext ------------------------------------------------------------------

DRMSCLIParser::NamedValueContext::NamedValueContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::NamedValueContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}

tree::TerminalNode* DRMSCLIParser::NamedValueContext::COLON() {
  return getToken(DRMSCLIParser::COLON, 0);
}

DRMSCLIParser::LiteralValueContext* DRMSCLIParser::NamedValueContext::literalValue() {
  return getRuleContext<DRMSCLIParser::LiteralValueContext>(0);
}


size_t DRMSCLIParser::NamedValueContext::getRuleIndex() const {
  return DRMSCLIParser::RuleNamedValue;
}


std::any DRMSCLIParser::NamedValueContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitNamedValue(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::NamedValueContext* DRMSCLIParser::namedValue() {
  NamedValueContext *_localctx = _tracker.createInstance<NamedValueContext>(_ctx, getState());
  enterRule(_localctx, 30, DRMSCLIParser::RuleNamedValue);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(343);
    match(DRMSCLIParser::NAME);
    setState(344);
    match(DRMSCLIParser::COLON);
    setState(345);
    literalValue();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ArrayLiteralContext ------------------------------------------------------------------

DRMSCLIParser::ArrayLiteralContext::ArrayLiteralContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ArrayLiteralContext::LBRACKET() {
  return getToken(DRMSCLIParser::LBRACKET, 0);
}

std::vector<DRMSCLIParser::LiteralValueContext *> DRMSCLIParser::ArrayLiteralContext::literalValue() {
  return getRuleContexts<DRMSCLIParser::LiteralValueContext>();
}

DRMSCLIParser::LiteralValueContext* DRMSCLIParser::ArrayLiteralContext::literalValue(size_t i) {
  return getRuleContext<DRMSCLIParser::LiteralValueContext>(i);
}

tree::TerminalNode* DRMSCLIParser::ArrayLiteralContext::RBRACKET() {
  return getToken(DRMSCLIParser::RBRACKET, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::ArrayLiteralContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::ArrayLiteralContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}


size_t DRMSCLIParser::ArrayLiteralContext::getRuleIndex() const {
  return DRMSCLIParser::RuleArrayLiteral;
}


std::any DRMSCLIParser::ArrayLiteralContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitArrayLiteral(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ArrayLiteralContext* DRMSCLIParser::arrayLiteral() {
  ArrayLiteralContext *_localctx = _tracker.createInstance<ArrayLiteralContext>(_ctx, getState());
  enterRule(_localctx, 32, DRMSCLIParser::RuleArrayLiteral);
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
    match(DRMSCLIParser::LBRACKET);
    setState(348);
    literalValue();
    setState(353);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == DRMSCLIParser::COMMA) {
      setState(349);
      match(DRMSCLIParser::COMMA);
      setState(350);
      literalValue();
      setState(355);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(356);
    match(DRMSCLIParser::RBRACKET);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- JsonObjectContext ------------------------------------------------------------------

DRMSCLIParser::JsonObjectContext::JsonObjectContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::JsonObjectContext::LBRACE() {
  return getToken(DRMSCLIParser::LBRACE, 0);
}

std::vector<DRMSCLIParser::JsonPairContext *> DRMSCLIParser::JsonObjectContext::jsonPair() {
  return getRuleContexts<DRMSCLIParser::JsonPairContext>();
}

DRMSCLIParser::JsonPairContext* DRMSCLIParser::JsonObjectContext::jsonPair(size_t i) {
  return getRuleContext<DRMSCLIParser::JsonPairContext>(i);
}

tree::TerminalNode* DRMSCLIParser::JsonObjectContext::RBRACE() {
  return getToken(DRMSCLIParser::RBRACE, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::JsonObjectContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::JsonObjectContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}


size_t DRMSCLIParser::JsonObjectContext::getRuleIndex() const {
  return DRMSCLIParser::RuleJsonObject;
}


std::any DRMSCLIParser::JsonObjectContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitJsonObject(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::JsonObjectContext* DRMSCLIParser::jsonObject() {
  JsonObjectContext *_localctx = _tracker.createInstance<JsonObjectContext>(_ctx, getState());
  enterRule(_localctx, 34, DRMSCLIParser::RuleJsonObject);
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
    setState(358);
    match(DRMSCLIParser::LBRACE);
    setState(359);
    jsonPair();
    setState(364);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == DRMSCLIParser::COMMA) {
      setState(360);
      match(DRMSCLIParser::COMMA);
      setState(361);
      jsonPair();
      setState(366);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(367);
    match(DRMSCLIParser::RBRACE);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- JsonPairContext ------------------------------------------------------------------

DRMSCLIParser::JsonPairContext::JsonPairContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::JsonPairContext::STRING() {
  return getToken(DRMSCLIParser::STRING, 0);
}

tree::TerminalNode* DRMSCLIParser::JsonPairContext::COLON() {
  return getToken(DRMSCLIParser::COLON, 0);
}

DRMSCLIParser::LiteralValueContext* DRMSCLIParser::JsonPairContext::literalValue() {
  return getRuleContext<DRMSCLIParser::LiteralValueContext>(0);
}


size_t DRMSCLIParser::JsonPairContext::getRuleIndex() const {
  return DRMSCLIParser::RuleJsonPair;
}


std::any DRMSCLIParser::JsonPairContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitJsonPair(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::JsonPairContext* DRMSCLIParser::jsonPair() {
  JsonPairContext *_localctx = _tracker.createInstance<JsonPairContext>(_ctx, getState());
  enterRule(_localctx, 36, DRMSCLIParser::RuleJsonPair);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(369);
    match(DRMSCLIParser::STRING);
    setState(370);
    match(DRMSCLIParser::COLON);
    setState(371);
    literalValue();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- DeleteStatementContext ------------------------------------------------------------------

DRMSCLIParser::DeleteStatementContext::DeleteStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::DeleteStatementContext::DELETE() {
  return getToken(DRMSCLIParser::DELETE, 0);
}

tree::TerminalNode* DRMSCLIParser::DeleteStatementContext::RESOURCE() {
  return getToken(DRMSCLIParser::RESOURCE, 0);
}

DRMSCLIParser::ResourceIdContext* DRMSCLIParser::DeleteStatementContext::resourceId() {
  return getRuleContext<DRMSCLIParser::ResourceIdContext>(0);
}


size_t DRMSCLIParser::DeleteStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleDeleteStatement;
}


std::any DRMSCLIParser::DeleteStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitDeleteStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::DeleteStatementContext* DRMSCLIParser::deleteStatement() {
  DeleteStatementContext *_localctx = _tracker.createInstance<DeleteStatementContext>(_ctx, getState());
  enterRule(_localctx, 38, DRMSCLIParser::RuleDeleteStatement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(373);
    match(DRMSCLIParser::DELETE);
    setState(374);
    match(DRMSCLIParser::RESOURCE);
    setState(375);
    resourceId();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- CreateSubscriptionStatementContext ------------------------------------------------------------------

DRMSCLIParser::CreateSubscriptionStatementContext::CreateSubscriptionStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::CreateSubscriptionStatementContext::CREATE() {
  return getToken(DRMSCLIParser::CREATE, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateSubscriptionStatementContext::SUBSCRIPTION() {
  return getToken(DRMSCLIParser::SUBSCRIPTION, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateSubscriptionStatementContext::FROM() {
  return getToken(DRMSCLIParser::FROM, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateSubscriptionStatementContext::TO() {
  return getToken(DRMSCLIParser::TO, 0);
}

std::vector<DRMSCLIParser::ResourceIdContext *> DRMSCLIParser::CreateSubscriptionStatementContext::resourceId() {
  return getRuleContexts<DRMSCLIParser::ResourceIdContext>();
}

DRMSCLIParser::ResourceIdContext* DRMSCLIParser::CreateSubscriptionStatementContext::resourceId(size_t i) {
  return getRuleContext<DRMSCLIParser::ResourceIdContext>(i);
}

DRMSCLIParser::StatusRefContext* DRMSCLIParser::CreateSubscriptionStatementContext::statusRef() {
  return getRuleContext<DRMSCLIParser::StatusRefContext>(0);
}

tree::TerminalNode* DRMSCLIParser::CreateSubscriptionStatementContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

DRMSCLIParser::SubscriptionParamsContext* DRMSCLIParser::CreateSubscriptionStatementContext::subscriptionParams() {
  return getRuleContext<DRMSCLIParser::SubscriptionParamsContext>(0);
}

tree::TerminalNode* DRMSCLIParser::CreateSubscriptionStatementContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}


size_t DRMSCLIParser::CreateSubscriptionStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleCreateSubscriptionStatement;
}


std::any DRMSCLIParser::CreateSubscriptionStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitCreateSubscriptionStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::CreateSubscriptionStatementContext* DRMSCLIParser::createSubscriptionStatement() {
  CreateSubscriptionStatementContext *_localctx = _tracker.createInstance<CreateSubscriptionStatementContext>(_ctx, getState());
  enterRule(_localctx, 40, DRMSCLIParser::RuleCreateSubscriptionStatement);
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
    setState(377);
    match(DRMSCLIParser::CREATE);
    setState(378);
    match(DRMSCLIParser::SUBSCRIPTION);
    setState(379);
    match(DRMSCLIParser::FROM);
    setState(382);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case DRMSCLIParser::NAME:
      case DRMSCLIParser::RESOURCE_ID: {
        setState(380);
        resourceId();
        break;
      }

      case DRMSCLIParser::STATUS: {
        setState(381);
        statusRef();
        break;
      }

    default:
      throw NoViableAltException(this);
    }
    setState(384);
    match(DRMSCLIParser::TO);
    setState(385);
    resourceId();
    setState(390);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == DRMSCLIParser::LPAREN) {
      setState(386);
      match(DRMSCLIParser::LPAREN);
      setState(387);
      subscriptionParams();
      setState(388);
      match(DRMSCLIParser::RPAREN);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- StatusRefContext ------------------------------------------------------------------

DRMSCLIParser::StatusRefContext::StatusRefContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::StatusRefContext::STATUS() {
  return getToken(DRMSCLIParser::STATUS, 0);
}

tree::TerminalNode* DRMSCLIParser::StatusRefContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::StatusRefContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}

tree::TerminalNode* DRMSCLIParser::StatusRefContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}


size_t DRMSCLIParser::StatusRefContext::getRuleIndex() const {
  return DRMSCLIParser::RuleStatusRef;
}


std::any DRMSCLIParser::StatusRefContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitStatusRef(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::StatusRefContext* DRMSCLIParser::statusRef() {
  StatusRefContext *_localctx = _tracker.createInstance<StatusRefContext>(_ctx, getState());
  enterRule(_localctx, 42, DRMSCLIParser::RuleStatusRef);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(392);
    match(DRMSCLIParser::STATUS);
    setState(393);
    match(DRMSCLIParser::LPAREN);
    setState(394);
    match(DRMSCLIParser::NAME);
    setState(395);
    match(DRMSCLIParser::RPAREN);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- SubscriptionParamsContext ------------------------------------------------------------------

DRMSCLIParser::SubscriptionParamsContext::SubscriptionParamsContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::SubscriptionParamsContext::EVENT_TYPE() {
  return getToken(DRMSCLIParser::EVENT_TYPE, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::SubscriptionParamsContext::COLON() {
  return getTokens(DRMSCLIParser::COLON);
}

tree::TerminalNode* DRMSCLIParser::SubscriptionParamsContext::COLON(size_t i) {
  return getToken(DRMSCLIParser::COLON, i);
}

tree::TerminalNode* DRMSCLIParser::SubscriptionParamsContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

std::vector<DRMSCLIParser::EventTypeContext *> DRMSCLIParser::SubscriptionParamsContext::eventType() {
  return getRuleContexts<DRMSCLIParser::EventTypeContext>();
}

DRMSCLIParser::EventTypeContext* DRMSCLIParser::SubscriptionParamsContext::eventType(size_t i) {
  return getRuleContext<DRMSCLIParser::EventTypeContext>(i);
}

tree::TerminalNode* DRMSCLIParser::SubscriptionParamsContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::SubscriptionParamsContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::SubscriptionParamsContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}

tree::TerminalNode* DRMSCLIParser::SubscriptionParamsContext::NOTIFICATION_CONTENT_TYPE() {
  return getToken(DRMSCLIParser::NOTIFICATION_CONTENT_TYPE, 0);
}

DRMSCLIParser::ContentTypeContext* DRMSCLIParser::SubscriptionParamsContext::contentType() {
  return getRuleContext<DRMSCLIParser::ContentTypeContext>(0);
}

tree::TerminalNode* DRMSCLIParser::SubscriptionParamsContext::DESCRIPTION() {
  return getToken(DRMSCLIParser::DESCRIPTION, 0);
}

DRMSCLIParser::StringValContext* DRMSCLIParser::SubscriptionParamsContext::stringVal() {
  return getRuleContext<DRMSCLIParser::StringValContext>(0);
}


size_t DRMSCLIParser::SubscriptionParamsContext::getRuleIndex() const {
  return DRMSCLIParser::RuleSubscriptionParams;
}


std::any DRMSCLIParser::SubscriptionParamsContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitSubscriptionParams(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::SubscriptionParamsContext* DRMSCLIParser::subscriptionParams() {
  SubscriptionParamsContext *_localctx = _tracker.createInstance<SubscriptionParamsContext>(_ctx, getState());
  enterRule(_localctx, 44, DRMSCLIParser::RuleSubscriptionParams);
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
    setState(397);
    match(DRMSCLIParser::EVENT_TYPE);
    setState(398);
    match(DRMSCLIParser::COLON);
    setState(399);
    match(DRMSCLIParser::LPAREN);
    setState(400);
    eventType();
    setState(405);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == DRMSCLIParser::COMMA) {
      setState(401);
      match(DRMSCLIParser::COMMA);
      setState(402);
      eventType();
      setState(407);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(408);
    match(DRMSCLIParser::RPAREN);
    setState(413);
    _errHandler->sync(this);

    switch (getInterpreter<atn::ParserATNSimulator>()->adaptivePredict(_input, 32, _ctx)) {
    case 1: {
      setState(409);
      match(DRMSCLIParser::COMMA);
      setState(410);
      match(DRMSCLIParser::DESCRIPTION);
      setState(411);
      match(DRMSCLIParser::COLON);
      setState(412);
      stringVal();
      break;
    }

    default:
      break;
    }
    setState(415);
    match(DRMSCLIParser::COMMA);
    setState(416);
    match(DRMSCLIParser::NOTIFICATION_CONTENT_TYPE);
    setState(417);
    match(DRMSCLIParser::COLON);
    setState(418);
    contentType();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- DeleteSubscriptionStatementContext ------------------------------------------------------------------

DRMSCLIParser::DeleteSubscriptionStatementContext::DeleteSubscriptionStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::DeleteSubscriptionStatementContext::DELETE() {
  return getToken(DRMSCLIParser::DELETE, 0);
}

tree::TerminalNode* DRMSCLIParser::DeleteSubscriptionStatementContext::SUBSCRIPTION() {
  return getToken(DRMSCLIParser::SUBSCRIPTION, 0);
}

tree::TerminalNode* DRMSCLIParser::DeleteSubscriptionStatementContext::ON() {
  return getToken(DRMSCLIParser::ON, 0);
}

std::vector<DRMSCLIParser::ResourceIdContext *> DRMSCLIParser::DeleteSubscriptionStatementContext::resourceId() {
  return getRuleContexts<DRMSCLIParser::ResourceIdContext>();
}

DRMSCLIParser::ResourceIdContext* DRMSCLIParser::DeleteSubscriptionStatementContext::resourceId(size_t i) {
  return getRuleContext<DRMSCLIParser::ResourceIdContext>(i);
}

tree::TerminalNode* DRMSCLIParser::DeleteSubscriptionStatementContext::TO() {
  return getToken(DRMSCLIParser::TO, 0);
}

tree::TerminalNode* DRMSCLIParser::DeleteSubscriptionStatementContext::TO_CACHE() {
  return getToken(DRMSCLIParser::TO_CACHE, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::DeleteSubscriptionStatementContext::STRING() {
  return getTokens(DRMSCLIParser::STRING);
}

tree::TerminalNode* DRMSCLIParser::DeleteSubscriptionStatementContext::STRING(size_t i) {
  return getToken(DRMSCLIParser::STRING, i);
}


size_t DRMSCLIParser::DeleteSubscriptionStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleDeleteSubscriptionStatement;
}


std::any DRMSCLIParser::DeleteSubscriptionStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitDeleteSubscriptionStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::DeleteSubscriptionStatementContext* DRMSCLIParser::deleteSubscriptionStatement() {
  DeleteSubscriptionStatementContext *_localctx = _tracker.createInstance<DeleteSubscriptionStatementContext>(_ctx, getState());
  enterRule(_localctx, 46, DRMSCLIParser::RuleDeleteSubscriptionStatement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(420);
    match(DRMSCLIParser::DELETE);
    setState(421);
    match(DRMSCLIParser::SUBSCRIPTION);
    setState(422);
    match(DRMSCLIParser::ON);
    setState(423);
    resourceId();
    setState(429);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case DRMSCLIParser::TO: {
        setState(424);
        match(DRMSCLIParser::TO);
        setState(425);
        resourceId();
        break;
      }

      case DRMSCLIParser::TO_CACHE: {
        setState(426);
        match(DRMSCLIParser::TO_CACHE);
        setState(427);
        match(DRMSCLIParser::STRING);
        setState(428);
        match(DRMSCLIParser::STRING);
        break;
      }

      case DRMSCLIParser::SEMI: {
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

//----------------- CreateDiscoveryStatementContext ------------------------------------------------------------------

DRMSCLIParser::CreateDiscoveryStatementContext::CreateDiscoveryStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::CREATE() {
  return getToken(DRMSCLIParser::CREATE, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::DISCOVERY() {
  return getToken(DRMSCLIParser::DISCOVERY, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::UUID() {
  return getToken(DRMSCLIParser::UUID, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::CreateDiscoveryStatementContext::COLON() {
  return getTokens(DRMSCLIParser::COLON);
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::COLON(size_t i) {
  return getToken(DRMSCLIParser::COLON, i);
}

DRMSCLIParser::StringValContext* DRMSCLIParser::CreateDiscoveryStatementContext::stringVal() {
  return getRuleContext<DRMSCLIParser::StringValContext>(0);
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::COMMA() {
  return getToken(DRMSCLIParser::COMMA, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::CONDITION() {
  return getToken(DRMSCLIParser::CONDITION, 0);
}

DRMSCLIParser::ConditionStatementContext* DRMSCLIParser::CreateDiscoveryStatementContext::conditionStatement() {
  return getRuleContext<DRMSCLIParser::ConditionStatementContext>(0);
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::ON() {
  return getToken(DRMSCLIParser::ON, 0);
}

DRMSCLIParser::ResourceIdContext* DRMSCLIParser::CreateDiscoveryStatementContext::resourceId() {
  return getRuleContext<DRMSCLIParser::ResourceIdContext>(0);
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::TO() {
  return getToken(DRMSCLIParser::TO, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateDiscoveryStatementContext::SERVICE() {
  return getToken(DRMSCLIParser::SERVICE, 0);
}

DRMSCLIParser::ServiceNameContext* DRMSCLIParser::CreateDiscoveryStatementContext::serviceName() {
  return getRuleContext<DRMSCLIParser::ServiceNameContext>(0);
}


size_t DRMSCLIParser::CreateDiscoveryStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleCreateDiscoveryStatement;
}


std::any DRMSCLIParser::CreateDiscoveryStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitCreateDiscoveryStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::CreateDiscoveryStatementContext* DRMSCLIParser::createDiscoveryStatement() {
  CreateDiscoveryStatementContext *_localctx = _tracker.createInstance<CreateDiscoveryStatementContext>(_ctx, getState());
  enterRule(_localctx, 48, DRMSCLIParser::RuleCreateDiscoveryStatement);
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
    setState(431);
    match(DRMSCLIParser::CREATE);
    setState(432);
    match(DRMSCLIParser::DISCOVERY);
    setState(433);
    match(DRMSCLIParser::LPAREN);
    setState(434);
    match(DRMSCLIParser::UUID);
    setState(435);
    match(DRMSCLIParser::COLON);
    setState(436);
    stringVal();
    setState(437);
    match(DRMSCLIParser::COMMA);
    setState(438);
    match(DRMSCLIParser::CONDITION);
    setState(439);
    match(DRMSCLIParser::COLON);
    setState(440);
    conditionStatement();
    setState(441);
    match(DRMSCLIParser::RPAREN);
    setState(442);
    match(DRMSCLIParser::ON);
    setState(443);
    resourceId();
    setState(447);
    _errHandler->sync(this);

    _la = _input->LA(1);
    if (_la == DRMSCLIParser::TO) {
      setState(444);
      match(DRMSCLIParser::TO);
      setState(445);
      match(DRMSCLIParser::SERVICE);
      setState(446);
      serviceName();
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- DeleteDiscoveryStatementContext ------------------------------------------------------------------

DRMSCLIParser::DeleteDiscoveryStatementContext::DeleteDiscoveryStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::DeleteDiscoveryStatementContext::DELETE() {
  return getToken(DRMSCLIParser::DELETE, 0);
}

tree::TerminalNode* DRMSCLIParser::DeleteDiscoveryStatementContext::DISCOVERY() {
  return getToken(DRMSCLIParser::DISCOVERY, 0);
}

tree::TerminalNode* DRMSCLIParser::DeleteDiscoveryStatementContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::DeleteDiscoveryStatementContext::UUID() {
  return getToken(DRMSCLIParser::UUID, 0);
}

tree::TerminalNode* DRMSCLIParser::DeleteDiscoveryStatementContext::COLON() {
  return getToken(DRMSCLIParser::COLON, 0);
}

DRMSCLIParser::StringValContext* DRMSCLIParser::DeleteDiscoveryStatementContext::stringVal() {
  return getRuleContext<DRMSCLIParser::StringValContext>(0);
}

tree::TerminalNode* DRMSCLIParser::DeleteDiscoveryStatementContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}


size_t DRMSCLIParser::DeleteDiscoveryStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleDeleteDiscoveryStatement;
}


std::any DRMSCLIParser::DeleteDiscoveryStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitDeleteDiscoveryStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::DeleteDiscoveryStatementContext* DRMSCLIParser::deleteDiscoveryStatement() {
  DeleteDiscoveryStatementContext *_localctx = _tracker.createInstance<DeleteDiscoveryStatementContext>(_ctx, getState());
  enterRule(_localctx, 50, DRMSCLIParser::RuleDeleteDiscoveryStatement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(449);
    match(DRMSCLIParser::DELETE);
    setState(450);
    match(DRMSCLIParser::DISCOVERY);
    setState(451);
    match(DRMSCLIParser::LPAREN);
    setState(452);
    match(DRMSCLIParser::UUID);
    setState(453);
    match(DRMSCLIParser::COLON);
    setState(454);
    stringVal();
    setState(455);
    match(DRMSCLIParser::RPAREN);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ConditionStatementContext ------------------------------------------------------------------

DRMSCLIParser::ConditionStatementContext::ConditionStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<DRMSCLIParser::ConditionContext *> DRMSCLIParser::ConditionStatementContext::condition() {
  return getRuleContexts<DRMSCLIParser::ConditionContext>();
}

DRMSCLIParser::ConditionContext* DRMSCLIParser::ConditionStatementContext::condition(size_t i) {
  return getRuleContext<DRMSCLIParser::ConditionContext>(i);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::ConditionStatementContext::AND() {
  return getTokens(DRMSCLIParser::AND);
}

tree::TerminalNode* DRMSCLIParser::ConditionStatementContext::AND(size_t i) {
  return getToken(DRMSCLIParser::AND, i);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::ConditionStatementContext::OR() {
  return getTokens(DRMSCLIParser::OR);
}

tree::TerminalNode* DRMSCLIParser::ConditionStatementContext::OR(size_t i) {
  return getToken(DRMSCLIParser::OR, i);
}


size_t DRMSCLIParser::ConditionStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleConditionStatement;
}


std::any DRMSCLIParser::ConditionStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitConditionStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ConditionStatementContext* DRMSCLIParser::conditionStatement() {
  ConditionStatementContext *_localctx = _tracker.createInstance<ConditionStatementContext>(_ctx, getState());
  enterRule(_localctx, 52, DRMSCLIParser::RuleConditionStatement);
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
    setState(457);
    condition();
    setState(462);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == DRMSCLIParser::AND

    || _la == DRMSCLIParser::OR) {
      setState(458);
      _la = _input->LA(1);
      if (!(_la == DRMSCLIParser::AND

      || _la == DRMSCLIParser::OR)) {
      _errHandler->recoverInline(this);
      }
      else {
        _errHandler->reportMatch(this);
        consume();
      }
      setState(459);
      condition();
      setState(464);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ConditionContext ------------------------------------------------------------------

DRMSCLIParser::ConditionContext::ConditionContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

std::vector<DRMSCLIParser::ValueContext *> DRMSCLIParser::ConditionContext::value() {
  return getRuleContexts<DRMSCLIParser::ValueContext>();
}

DRMSCLIParser::ValueContext* DRMSCLIParser::ConditionContext::value(size_t i) {
  return getRuleContext<DRMSCLIParser::ValueContext>(i);
}

tree::TerminalNode* DRMSCLIParser::ConditionContext::EQ() {
  return getToken(DRMSCLIParser::EQ, 0);
}

tree::TerminalNode* DRMSCLIParser::ConditionContext::LT() {
  return getToken(DRMSCLIParser::LT, 0);
}

tree::TerminalNode* DRMSCLIParser::ConditionContext::GT() {
  return getToken(DRMSCLIParser::GT, 0);
}

tree::TerminalNode* DRMSCLIParser::ConditionContext::NEQ() {
  return getToken(DRMSCLIParser::NEQ, 0);
}

tree::TerminalNode* DRMSCLIParser::ConditionContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::ConditionContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::ConditionContext::HAS_CHILDREN() {
  return getToken(DRMSCLIParser::HAS_CHILDREN, 0);
}

tree::TerminalNode* DRMSCLIParser::ConditionContext::HAS_COLUMNS() {
  return getToken(DRMSCLIParser::HAS_COLUMNS, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::ConditionContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::ConditionContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}


size_t DRMSCLIParser::ConditionContext::getRuleIndex() const {
  return DRMSCLIParser::RuleCondition;
}


std::any DRMSCLIParser::ConditionContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitCondition(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ConditionContext* DRMSCLIParser::condition() {
  ConditionContext *_localctx = _tracker.createInstance<ConditionContext>(_ctx, getState());
  enterRule(_localctx, 54, DRMSCLIParser::RuleCondition);
  size_t _la = 0;

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    setState(490);
    _errHandler->sync(this);
    switch (_input->LA(1)) {
      case DRMSCLIParser::TRUE_VAL:
      case DRMSCLIParser::FALSE_VAL:
      case DRMSCLIParser::INTEGER:
      case DRMSCLIParser::FLOAT:
      case DRMSCLIParser::STRING:
      case DRMSCLIParser::NAME: {
        enterOuterAlt(_localctx, 1);
        setState(465);
        value();
        setState(474);
        _errHandler->sync(this);
        switch (_input->LA(1)) {
          case DRMSCLIParser::EQ: {
            setState(466);
            match(DRMSCLIParser::EQ);
            break;
          }

          case DRMSCLIParser::LT: {
            setState(467);
            match(DRMSCLIParser::LT);
            setState(468);
            match(DRMSCLIParser::GT);
            break;
          }

          case DRMSCLIParser::GT: {
            setState(469);
            match(DRMSCLIParser::GT);
            setState(471);
            _errHandler->sync(this);

            _la = _input->LA(1);
            if (_la == DRMSCLIParser::EQ) {
              setState(470);
              match(DRMSCLIParser::EQ);
            }
            break;
          }

          case DRMSCLIParser::NEQ: {
            setState(473);
            match(DRMSCLIParser::NEQ);
            break;
          }

        default:
          throw NoViableAltException(this);
        }
        setState(476);
        value();
        break;
      }

      case DRMSCLIParser::HAS_CHILDREN:
      case DRMSCLIParser::HAS_COLUMNS: {
        enterOuterAlt(_localctx, 2);
        setState(478);
        _la = _input->LA(1);
        if (!(_la == DRMSCLIParser::HAS_CHILDREN

        || _la == DRMSCLIParser::HAS_COLUMNS)) {
        _errHandler->recoverInline(this);
        }
        else {
          _errHandler->reportMatch(this);
          consume();
        }
        setState(479);
        match(DRMSCLIParser::LPAREN);
        setState(480);
        value();
        setState(485);
        _errHandler->sync(this);
        _la = _input->LA(1);
        while (_la == DRMSCLIParser::COMMA) {
          setState(481);
          match(DRMSCLIParser::COMMA);
          setState(482);
          value();
          setState(487);
          _errHandler->sync(this);
          _la = _input->LA(1);
        }
        setState(488);
        match(DRMSCLIParser::RPAREN);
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

//----------------- ServiceStartStatementContext ------------------------------------------------------------------

DRMSCLIParser::ServiceStartStatementContext::ServiceStartStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ServiceStartStatementContext::START() {
  return getToken(DRMSCLIParser::START, 0);
}

DRMSCLIParser::ServiceCallingStatementContext* DRMSCLIParser::ServiceStartStatementContext::serviceCallingStatement() {
  return getRuleContext<DRMSCLIParser::ServiceCallingStatementContext>(0);
}

tree::TerminalNode* DRMSCLIParser::ServiceStartStatementContext::AS() {
  return getToken(DRMSCLIParser::AS, 0);
}

DRMSCLIParser::ServiceNameContext* DRMSCLIParser::ServiceStartStatementContext::serviceName() {
  return getRuleContext<DRMSCLIParser::ServiceNameContext>(0);
}


size_t DRMSCLIParser::ServiceStartStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleServiceStartStatement;
}


std::any DRMSCLIParser::ServiceStartStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitServiceStartStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ServiceStartStatementContext* DRMSCLIParser::serviceStartStatement() {
  ServiceStartStatementContext *_localctx = _tracker.createInstance<ServiceStartStatementContext>(_ctx, getState());
  enterRule(_localctx, 56, DRMSCLIParser::RuleServiceStartStatement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(492);
    match(DRMSCLIParser::START);
    setState(493);
    serviceCallingStatement();
    setState(494);
    match(DRMSCLIParser::AS);
    setState(495);
    serviceName();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ServiceStopStatementContext ------------------------------------------------------------------

DRMSCLIParser::ServiceStopStatementContext::ServiceStopStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ServiceStopStatementContext::STOP() {
  return getToken(DRMSCLIParser::STOP, 0);
}

tree::TerminalNode* DRMSCLIParser::ServiceStopStatementContext::SERVICE() {
  return getToken(DRMSCLIParser::SERVICE, 0);
}

DRMSCLIParser::ServiceNameContext* DRMSCLIParser::ServiceStopStatementContext::serviceName() {
  return getRuleContext<DRMSCLIParser::ServiceNameContext>(0);
}


size_t DRMSCLIParser::ServiceStopStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleServiceStopStatement;
}


std::any DRMSCLIParser::ServiceStopStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitServiceStopStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ServiceStopStatementContext* DRMSCLIParser::serviceStopStatement() {
  ServiceStopStatementContext *_localctx = _tracker.createInstance<ServiceStopStatementContext>(_ctx, getState());
  enterRule(_localctx, 58, DRMSCLIParser::RuleServiceStopStatement);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(497);
    match(DRMSCLIParser::STOP);
    setState(498);
    match(DRMSCLIParser::SERVICE);
    setState(499);
    serviceName();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- CreateResourceTreeStatementContext ------------------------------------------------------------------

DRMSCLIParser::CreateResourceTreeStatementContext::CreateResourceTreeStatementContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::CreateResourceTreeStatementContext::CREATE() {
  return getToken(DRMSCLIParser::CREATE, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateResourceTreeStatementContext::RESOURCE_TREE() {
  return getToken(DRMSCLIParser::RESOURCE_TREE, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateResourceTreeStatementContext::LPAREN() {
  return getToken(DRMSCLIParser::LPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateResourceTreeStatementContext::PATH() {
  return getToken(DRMSCLIParser::PATH, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::CreateResourceTreeStatementContext::COLON() {
  return getTokens(DRMSCLIParser::COLON);
}

tree::TerminalNode* DRMSCLIParser::CreateResourceTreeStatementContext::COLON(size_t i) {
  return getToken(DRMSCLIParser::COLON, i);
}

tree::TerminalNode* DRMSCLIParser::CreateResourceTreeStatementContext::STRING() {
  return getToken(DRMSCLIParser::STRING, 0);
}

std::vector<tree::TerminalNode *> DRMSCLIParser::CreateResourceTreeStatementContext::COMMA() {
  return getTokens(DRMSCLIParser::COMMA);
}

tree::TerminalNode* DRMSCLIParser::CreateResourceTreeStatementContext::COMMA(size_t i) {
  return getToken(DRMSCLIParser::COMMA, i);
}

tree::TerminalNode* DRMSCLIParser::CreateResourceTreeStatementContext::NAME_KW() {
  return getToken(DRMSCLIParser::NAME_KW, 0);
}

std::vector<DRMSCLIParser::StringValContext *> DRMSCLIParser::CreateResourceTreeStatementContext::stringVal() {
  return getRuleContexts<DRMSCLIParser::StringValContext>();
}

DRMSCLIParser::StringValContext* DRMSCLIParser::CreateResourceTreeStatementContext::stringVal(size_t i) {
  return getRuleContext<DRMSCLIParser::StringValContext>(i);
}

tree::TerminalNode* DRMSCLIParser::CreateResourceTreeStatementContext::RPAREN() {
  return getToken(DRMSCLIParser::RPAREN, 0);
}

tree::TerminalNode* DRMSCLIParser::CreateResourceTreeStatementContext::TO() {
  return getToken(DRMSCLIParser::TO, 0);
}

DRMSCLIParser::ResourceIdContext* DRMSCLIParser::CreateResourceTreeStatementContext::resourceId() {
  return getRuleContext<DRMSCLIParser::ResourceIdContext>(0);
}

std::vector<DRMSCLIParser::ValueContext *> DRMSCLIParser::CreateResourceTreeStatementContext::value() {
  return getRuleContexts<DRMSCLIParser::ValueContext>();
}

DRMSCLIParser::ValueContext* DRMSCLIParser::CreateResourceTreeStatementContext::value(size_t i) {
  return getRuleContext<DRMSCLIParser::ValueContext>(i);
}


size_t DRMSCLIParser::CreateResourceTreeStatementContext::getRuleIndex() const {
  return DRMSCLIParser::RuleCreateResourceTreeStatement;
}


std::any DRMSCLIParser::CreateResourceTreeStatementContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitCreateResourceTreeStatement(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::CreateResourceTreeStatementContext* DRMSCLIParser::createResourceTreeStatement() {
  CreateResourceTreeStatementContext *_localctx = _tracker.createInstance<CreateResourceTreeStatementContext>(_ctx, getState());
  enterRule(_localctx, 60, DRMSCLIParser::RuleCreateResourceTreeStatement);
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
    setState(501);
    match(DRMSCLIParser::CREATE);
    setState(502);
    match(DRMSCLIParser::RESOURCE_TREE);
    setState(503);
    match(DRMSCLIParser::LPAREN);
    setState(504);
    match(DRMSCLIParser::PATH);
    setState(505);
    match(DRMSCLIParser::COLON);
    setState(506);
    match(DRMSCLIParser::STRING);
    setState(507);
    match(DRMSCLIParser::COMMA);
    setState(508);
    match(DRMSCLIParser::NAME_KW);
    setState(509);
    match(DRMSCLIParser::COLON);
    setState(510);
    stringVal();
    setState(518);
    _errHandler->sync(this);
    _la = _input->LA(1);
    while (_la == DRMSCLIParser::COMMA) {
      setState(511);
      match(DRMSCLIParser::COMMA);
      setState(512);
      stringVal();
      setState(513);
      match(DRMSCLIParser::COLON);
      setState(514);
      value();
      setState(520);
      _errHandler->sync(this);
      _la = _input->LA(1);
    }
    setState(521);
    match(DRMSCLIParser::RPAREN);
    setState(522);
    match(DRMSCLIParser::TO);
    setState(523);
    resourceId();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ResourceIdContext ------------------------------------------------------------------

DRMSCLIParser::ResourceIdContext::ResourceIdContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ResourceIdContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}

tree::TerminalNode* DRMSCLIParser::ResourceIdContext::RESOURCE_ID() {
  return getToken(DRMSCLIParser::RESOURCE_ID, 0);
}


size_t DRMSCLIParser::ResourceIdContext::getRuleIndex() const {
  return DRMSCLIParser::RuleResourceId;
}


std::any DRMSCLIParser::ResourceIdContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitResourceId(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ResourceIdContext* DRMSCLIParser::resourceId() {
  ResourceIdContext *_localctx = _tracker.createInstance<ResourceIdContext>(_ctx, getState());
  enterRule(_localctx, 62, DRMSCLIParser::RuleResourceId);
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
    setState(525);
    _la = _input->LA(1);
    if (!(_la == DRMSCLIParser::NAME

    || _la == DRMSCLIParser::RESOURCE_ID)) {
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

//----------------- StringValContext ------------------------------------------------------------------

DRMSCLIParser::StringValContext::StringValContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::StringValContext::STRING() {
  return getToken(DRMSCLIParser::STRING, 0);
}

tree::TerminalNode* DRMSCLIParser::StringValContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}


size_t DRMSCLIParser::StringValContext::getRuleIndex() const {
  return DRMSCLIParser::RuleStringVal;
}


std::any DRMSCLIParser::StringValContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitStringVal(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::StringValContext* DRMSCLIParser::stringVal() {
  StringValContext *_localctx = _tracker.createInstance<StringValContext>(_ctx, getState());
  enterRule(_localctx, 64, DRMSCLIParser::RuleStringVal);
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
    setState(527);
    _la = _input->LA(1);
    if (!(_la == DRMSCLIParser::STRING

    || _la == DRMSCLIParser::NAME)) {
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

//----------------- BoolValContext ------------------------------------------------------------------

DRMSCLIParser::BoolValContext::BoolValContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::BoolValContext::TRUE_VAL() {
  return getToken(DRMSCLIParser::TRUE_VAL, 0);
}

tree::TerminalNode* DRMSCLIParser::BoolValContext::FALSE_VAL() {
  return getToken(DRMSCLIParser::FALSE_VAL, 0);
}


size_t DRMSCLIParser::BoolValContext::getRuleIndex() const {
  return DRMSCLIParser::RuleBoolVal;
}


std::any DRMSCLIParser::BoolValContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitBoolVal(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::BoolValContext* DRMSCLIParser::boolVal() {
  BoolValContext *_localctx = _tracker.createInstance<BoolValContext>(_ctx, getState());
  enterRule(_localctx, 66, DRMSCLIParser::RuleBoolVal);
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
    if (!(_la == DRMSCLIParser::TRUE_VAL

    || _la == DRMSCLIParser::FALSE_VAL)) {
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

//----------------- DataTypeContext ------------------------------------------------------------------

DRMSCLIParser::DataTypeContext::DataTypeContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::DataTypeContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}


size_t DRMSCLIParser::DataTypeContext::getRuleIndex() const {
  return DRMSCLIParser::RuleDataType;
}


std::any DRMSCLIParser::DataTypeContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitDataType(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::DataTypeContext* DRMSCLIParser::dataType() {
  DataTypeContext *_localctx = _tracker.createInstance<DataTypeContext>(_ctx, getState());
  enterRule(_localctx, 68, DRMSCLIParser::RuleDataType);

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
    match(DRMSCLIParser::NAME);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ResourceTypeNameContext ------------------------------------------------------------------

DRMSCLIParser::ResourceTypeNameContext::ResourceTypeNameContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ResourceTypeNameContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}


size_t DRMSCLIParser::ResourceTypeNameContext::getRuleIndex() const {
  return DRMSCLIParser::RuleResourceTypeName;
}


std::any DRMSCLIParser::ResourceTypeNameContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitResourceTypeName(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ResourceTypeNameContext* DRMSCLIParser::resourceTypeName() {
  ResourceTypeNameContext *_localctx = _tracker.createInstance<ResourceTypeNameContext>(_ctx, getState());
  enterRule(_localctx, 70, DRMSCLIParser::RuleResourceTypeName);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(533);
    match(DRMSCLIParser::NAME);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ParamsPairContext ------------------------------------------------------------------

DRMSCLIParser::ParamsPairContext::ParamsPairContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ParamsPairContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}

tree::TerminalNode* DRMSCLIParser::ParamsPairContext::COLON() {
  return getToken(DRMSCLIParser::COLON, 0);
}

DRMSCLIParser::ValueContext* DRMSCLIParser::ParamsPairContext::value() {
  return getRuleContext<DRMSCLIParser::ValueContext>(0);
}


size_t DRMSCLIParser::ParamsPairContext::getRuleIndex() const {
  return DRMSCLIParser::RuleParamsPair;
}


std::any DRMSCLIParser::ParamsPairContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitParamsPair(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ParamsPairContext* DRMSCLIParser::paramsPair() {
  ParamsPairContext *_localctx = _tracker.createInstance<ParamsPairContext>(_ctx, getState());
  enterRule(_localctx, 72, DRMSCLIParser::RuleParamsPair);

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
    match(DRMSCLIParser::NAME);
    setState(536);
    match(DRMSCLIParser::COLON);
    setState(537);
    value();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- KeyTypePairContext ------------------------------------------------------------------

DRMSCLIParser::KeyTypePairContext::KeyTypePairContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::KeyTypePairContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}

tree::TerminalNode* DRMSCLIParser::KeyTypePairContext::COLON() {
  return getToken(DRMSCLIParser::COLON, 0);
}

DRMSCLIParser::DataTypeContext* DRMSCLIParser::KeyTypePairContext::dataType() {
  return getRuleContext<DRMSCLIParser::DataTypeContext>(0);
}


size_t DRMSCLIParser::KeyTypePairContext::getRuleIndex() const {
  return DRMSCLIParser::RuleKeyTypePair;
}


std::any DRMSCLIParser::KeyTypePairContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitKeyTypePair(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::KeyTypePairContext* DRMSCLIParser::keyTypePair() {
  KeyTypePairContext *_localctx = _tracker.createInstance<KeyTypePairContext>(_ctx, getState());
  enterRule(_localctx, 74, DRMSCLIParser::RuleKeyTypePair);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(539);
    match(DRMSCLIParser::NAME);
    setState(540);
    match(DRMSCLIParser::COLON);
    setState(541);
    dataType();
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

//----------------- ValueContext ------------------------------------------------------------------

DRMSCLIParser::ValueContext::ValueContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ValueContext::STRING() {
  return getToken(DRMSCLIParser::STRING, 0);
}

tree::TerminalNode* DRMSCLIParser::ValueContext::INTEGER() {
  return getToken(DRMSCLIParser::INTEGER, 0);
}

tree::TerminalNode* DRMSCLIParser::ValueContext::FLOAT() {
  return getToken(DRMSCLIParser::FLOAT, 0);
}

tree::TerminalNode* DRMSCLIParser::ValueContext::TRUE_VAL() {
  return getToken(DRMSCLIParser::TRUE_VAL, 0);
}

tree::TerminalNode* DRMSCLIParser::ValueContext::FALSE_VAL() {
  return getToken(DRMSCLIParser::FALSE_VAL, 0);
}

tree::TerminalNode* DRMSCLIParser::ValueContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}


size_t DRMSCLIParser::ValueContext::getRuleIndex() const {
  return DRMSCLIParser::RuleValue;
}


std::any DRMSCLIParser::ValueContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitValue(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ValueContext* DRMSCLIParser::value() {
  ValueContext *_localctx = _tracker.createInstance<ValueContext>(_ctx, getState());
  enterRule(_localctx, 76, DRMSCLIParser::RuleValue);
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
    setState(543);
    _la = _input->LA(1);
    if (!(((((_la - 30) & ~ 0x3fULL) == 0) &&
      ((1ULL << (_la - 30)) & ((1ULL << (DRMSCLIParser::TRUE_VAL - 30))
      | (1ULL << (DRMSCLIParser::FALSE_VAL - 30))
      | (1ULL << (DRMSCLIParser::INTEGER - 30))
      | (1ULL << (DRMSCLIParser::FLOAT - 30))
      | (1ULL << (DRMSCLIParser::STRING - 30))
      | (1ULL << (DRMSCLIParser::NAME - 30)))) != 0))) {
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

//----------------- EventTypeContext ------------------------------------------------------------------

DRMSCLIParser::EventTypeContext::EventTypeContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::EventTypeContext::UPDATED() {
  return getToken(DRMSCLIParser::UPDATED, 0);
}

tree::TerminalNode* DRMSCLIParser::EventTypeContext::CHILD_CREATE() {
  return getToken(DRMSCLIParser::CHILD_CREATE, 0);
}

tree::TerminalNode* DRMSCLIParser::EventTypeContext::CHILD_DELETE() {
  return getToken(DRMSCLIParser::CHILD_DELETE, 0);
}

tree::TerminalNode* DRMSCLIParser::EventTypeContext::DELETED() {
  return getToken(DRMSCLIParser::DELETED, 0);
}


size_t DRMSCLIParser::EventTypeContext::getRuleIndex() const {
  return DRMSCLIParser::RuleEventType;
}


std::any DRMSCLIParser::EventTypeContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitEventType(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::EventTypeContext* DRMSCLIParser::eventType() {
  EventTypeContext *_localctx = _tracker.createInstance<EventTypeContext>(_ctx, getState());
  enterRule(_localctx, 78, DRMSCLIParser::RuleEventType);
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
    setState(545);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << DRMSCLIParser::UPDATED)
      | (1ULL << DRMSCLIParser::CHILD_CREATE)
      | (1ULL << DRMSCLIParser::CHILD_DELETE)
      | (1ULL << DRMSCLIParser::DELETED))) != 0))) {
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

//----------------- ContentTypeContext ------------------------------------------------------------------

DRMSCLIParser::ContentTypeContext::ContentTypeContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ContentTypeContext::MODIFIED_ATTRIBUTE() {
  return getToken(DRMSCLIParser::MODIFIED_ATTRIBUTE, 0);
}

tree::TerminalNode* DRMSCLIParser::ContentTypeContext::WHOLE_RESOURCE() {
  return getToken(DRMSCLIParser::WHOLE_RESOURCE, 0);
}

tree::TerminalNode* DRMSCLIParser::ContentTypeContext::RESOURCE_STRUCTURE_ONLY() {
  return getToken(DRMSCLIParser::RESOURCE_STRUCTURE_ONLY, 0);
}

tree::TerminalNode* DRMSCLIParser::ContentTypeContext::REFERENCE_ONLY() {
  return getToken(DRMSCLIParser::REFERENCE_ONLY, 0);
}


size_t DRMSCLIParser::ContentTypeContext::getRuleIndex() const {
  return DRMSCLIParser::RuleContentType;
}


std::any DRMSCLIParser::ContentTypeContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitContentType(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ContentTypeContext* DRMSCLIParser::contentType() {
  ContentTypeContext *_localctx = _tracker.createInstance<ContentTypeContext>(_ctx, getState());
  enterRule(_localctx, 80, DRMSCLIParser::RuleContentType);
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
    setState(547);
    _la = _input->LA(1);
    if (!((((_la & ~ 0x3fULL) == 0) &&
      ((1ULL << _la) & ((1ULL << DRMSCLIParser::MODIFIED_ATTRIBUTE)
      | (1ULL << DRMSCLIParser::WHOLE_RESOURCE)
      | (1ULL << DRMSCLIParser::RESOURCE_STRUCTURE_ONLY)
      | (1ULL << DRMSCLIParser::REFERENCE_ONLY))) != 0))) {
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

//----------------- ServiceNameContext ------------------------------------------------------------------

DRMSCLIParser::ServiceNameContext::ServiceNameContext(ParserRuleContext *parent, size_t invokingState)
  : ParserRuleContext(parent, invokingState) {
}

tree::TerminalNode* DRMSCLIParser::ServiceNameContext::NAME() {
  return getToken(DRMSCLIParser::NAME, 0);
}


size_t DRMSCLIParser::ServiceNameContext::getRuleIndex() const {
  return DRMSCLIParser::RuleServiceName;
}


std::any DRMSCLIParser::ServiceNameContext::accept(tree::ParseTreeVisitor *visitor) {
  if (auto parserVisitor = dynamic_cast<DRMSCLIVisitor*>(visitor))
    return parserVisitor->visitServiceName(this);
  else
    return visitor->visitChildren(this);
}

DRMSCLIParser::ServiceNameContext* DRMSCLIParser::serviceName() {
  ServiceNameContext *_localctx = _tracker.createInstance<ServiceNameContext>(_ctx, getState());
  enterRule(_localctx, 82, DRMSCLIParser::RuleServiceName);

#if __cplusplus > 201703L
  auto onExit = finally([=, this] {
#else
  auto onExit = finally([=] {
#endif
    exitRule();
  });
  try {
    enterOuterAlt(_localctx, 1);
    setState(549);
    match(DRMSCLIParser::NAME);
   
  }
  catch (RecognitionException &e) {
    _errHandler->reportError(this, e);
    _localctx->exception = std::current_exception();
    _errHandler->recover(this, _localctx->exception);
  }

  return _localctx;
}

void DRMSCLIParser::initialize() {
  std::call_once(drmscliParserOnceFlag, drmscliParserInitialize);
}
