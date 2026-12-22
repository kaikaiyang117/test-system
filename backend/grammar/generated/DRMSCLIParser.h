
// Generated from DRMSCLI.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"




class  DRMSCLIParser : public antlr4::Parser {
public:
  enum {
    CREATE = 1, RETRIEVE = 2, UPDATE = 3, DELETE = 4, START = 5, STOP = 6, 
    ATTRIBUTE = 7, DATA_TABLE = 8, COMMAND = 9, RESOURCE_OBJECT = 10, RESOURCE_TREE = 11, 
    SUBSCRIPTION = 12, DISCOVERY = 13, RESOURCE = 14, TO = 15, TO_CACHE = 16, 
    FROM = 17, WHERE = 18, ON = 19, AS = 20, SERVICE = 21, COLUMNS = 22, 
    EXECUTE = 23, WITH_KW = 24, ARGS = 25, STATUS = 26, BASIC_SERVICE = 27, 
    PAGINATION = 28, SQLRETRIEVE = 29, TRUE_VAL = 30, FALSE_VAL = 31, RESOURCE_NAME = 32, 
    TYPE = 33, READ_ONLY = 34, DATA = 35, COLUMNS_COLON = 36, DEPTH = 37, 
    RESOURCE_TYPES_LPAREN = 38, EXCLUSION = 39, LIMIT = 40, OFFSET = 41, 
    LENGTHEN = 42, ORDER = 43, PATH = 44, SQL_CMD = 45, UUID = 46, CONDITION = 47, 
    DESCRIPTION = 48, EVENT_TYPE = 49, NOTIFICATION_CONTENT_TYPE = 50, NAME_KW = 51, 
    UPDATED = 52, CHILD_CREATE = 53, CHILD_DELETE = 54, DELETED = 55, MODIFIED_ATTRIBUTE = 56, 
    WHOLE_RESOURCE = 57, RESOURCE_STRUCTURE_ONLY = 58, REFERENCE_ONLY = 59, 
    DESCENDING = 60, ASCENDING = 61, HAS_CHILDREN = 62, HAS_COLUMNS = 63, 
    EQ = 64, NEQ = 65, LTE = 66, GTE = 67, LT = 68, GT = 69, AND = 70, OR = 71, 
    LPAREN = 72, RPAREN = 73, LBRACE = 74, RBRACE = 75, LBRACKET = 76, RBRACKET = 77, 
    COMMA = 78, COLON = 79, DOT = 80, SEMI = 81, INTEGER = 82, FLOAT = 83, 
    STRING = 84, NAME = 85, RESOURCE_ID = 86, WS = 87, LINE_COMMENT = 88
  };

  enum {
    RuleProgram = 0, RuleStatement = 1, RuleCreateStatement = 2, RuleAttributeCreateParams = 3, 
    RuleResourceObjectCreateParams = 4, RuleTableCreateParams = 5, RuleRetrieveStatement = 6, 
    RuleDiscoveryArg = 7, RulePaginationParams = 8, RulePaginationArg = 9, 
    RuleServiceCallingStatement = 10, RuleUpdateStatement = 11, RuleCmdArgs = 12, 
    RuleLiteralValue = 13, RuleDotName = 14, RuleNamedValue = 15, RuleArrayLiteral = 16, 
    RuleJsonObject = 17, RuleJsonPair = 18, RuleDeleteStatement = 19, RuleCreateSubscriptionStatement = 20, 
    RuleStatusRef = 21, RuleSubscriptionParams = 22, RuleDeleteSubscriptionStatement = 23, 
    RuleCreateDiscoveryStatement = 24, RuleDeleteDiscoveryStatement = 25, 
    RuleConditionStatement = 26, RuleCondition = 27, RuleServiceStartStatement = 28, 
    RuleServiceStopStatement = 29, RuleCreateResourceTreeStatement = 30, 
    RuleResourceId = 31, RuleStringVal = 32, RuleBoolVal = 33, RuleDataType = 34, 
    RuleResourceTypeName = 35, RuleParamsPair = 36, RuleKeyTypePair = 37, 
    RuleValue = 38, RuleEventType = 39, RuleContentType = 40, RuleServiceName = 41
  };

  explicit DRMSCLIParser(antlr4::TokenStream *input);

  DRMSCLIParser(antlr4::TokenStream *input, const antlr4::atn::ParserATNSimulatorOptions &options);

  ~DRMSCLIParser() override;

  std::string getGrammarFileName() const override;

  const antlr4::atn::ATN& getATN() const override;

  const std::vector<std::string>& getRuleNames() const override;

  const antlr4::dfa::Vocabulary& getVocabulary() const override;

  antlr4::atn::SerializedATNView getSerializedATN() const override;


  class ProgramContext;
  class StatementContext;
  class CreateStatementContext;
  class AttributeCreateParamsContext;
  class ResourceObjectCreateParamsContext;
  class TableCreateParamsContext;
  class RetrieveStatementContext;
  class DiscoveryArgContext;
  class PaginationParamsContext;
  class PaginationArgContext;
  class ServiceCallingStatementContext;
  class UpdateStatementContext;
  class CmdArgsContext;
  class LiteralValueContext;
  class DotNameContext;
  class NamedValueContext;
  class ArrayLiteralContext;
  class JsonObjectContext;
  class JsonPairContext;
  class DeleteStatementContext;
  class CreateSubscriptionStatementContext;
  class StatusRefContext;
  class SubscriptionParamsContext;
  class DeleteSubscriptionStatementContext;
  class CreateDiscoveryStatementContext;
  class DeleteDiscoveryStatementContext;
  class ConditionStatementContext;
  class ConditionContext;
  class ServiceStartStatementContext;
  class ServiceStopStatementContext;
  class CreateResourceTreeStatementContext;
  class ResourceIdContext;
  class StringValContext;
  class BoolValContext;
  class DataTypeContext;
  class ResourceTypeNameContext;
  class ParamsPairContext;
  class KeyTypePairContext;
  class ValueContext;
  class EventTypeContext;
  class ContentTypeContext;
  class ServiceNameContext; 

  class  ProgramContext : public antlr4::ParserRuleContext {
  public:
    ProgramContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *EOF();
    std::vector<StatementContext *> statement();
    StatementContext* statement(size_t i);
    std::vector<antlr4::tree::TerminalNode *> SEMI();
    antlr4::tree::TerminalNode* SEMI(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ProgramContext* program();

  class  StatementContext : public antlr4::ParserRuleContext {
  public:
    StatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    CreateStatementContext *createStatement();
    RetrieveStatementContext *retrieveStatement();
    UpdateStatementContext *updateStatement();
    DeleteStatementContext *deleteStatement();
    CreateSubscriptionStatementContext *createSubscriptionStatement();
    DeleteSubscriptionStatementContext *deleteSubscriptionStatement();
    CreateDiscoveryStatementContext *createDiscoveryStatement();
    DeleteDiscoveryStatementContext *deleteDiscoveryStatement();
    ServiceStartStatementContext *serviceStartStatement();
    ServiceStopStatementContext *serviceStopStatement();
    CreateResourceTreeStatementContext *createResourceTreeStatement();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StatementContext* statement();

  class  CreateStatementContext : public antlr4::ParserRuleContext {
  public:
    CreateStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *CREATE();
    antlr4::tree::TerminalNode *TO();
    ResourceIdContext *resourceId();
    antlr4::tree::TerminalNode *ATTRIBUTE();
    antlr4::tree::TerminalNode *LPAREN();
    AttributeCreateParamsContext *attributeCreateParams();
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *DATA_TABLE();
    TableCreateParamsContext *tableCreateParams();
    antlr4::tree::TerminalNode *COMMAND();
    antlr4::tree::TerminalNode *RESOURCE_OBJECT();
    ResourceObjectCreateParamsContext *resourceObjectCreateParams();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  CreateStatementContext* createStatement();

  class  AttributeCreateParamsContext : public antlr4::ParserRuleContext {
  public:
    AttributeCreateParamsContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *RESOURCE_NAME();
    std::vector<antlr4::tree::TerminalNode *> COLON();
    antlr4::tree::TerminalNode* COLON(size_t i);
    std::vector<StringValContext *> stringVal();
    StringValContext* stringVal(size_t i);
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);
    antlr4::tree::TerminalNode *TYPE();
    DataTypeContext *dataType();
    antlr4::tree::TerminalNode *READ_ONLY();
    BoolValContext *boolVal();
    antlr4::tree::TerminalNode *DATA();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AttributeCreateParamsContext* attributeCreateParams();

  class  ResourceObjectCreateParamsContext : public antlr4::ParserRuleContext {
  public:
    ResourceObjectCreateParamsContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *RESOURCE_NAME();
    antlr4::tree::TerminalNode *COLON();
    StringValContext *stringVal();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ResourceObjectCreateParamsContext* resourceObjectCreateParams();

  class  TableCreateParamsContext : public antlr4::ParserRuleContext {
  public:
    TableCreateParamsContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *RESOURCE_NAME();
    std::vector<antlr4::tree::TerminalNode *> COLON();
    antlr4::tree::TerminalNode* COLON(size_t i);
    StringValContext *stringVal();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);
    antlr4::tree::TerminalNode *COLUMNS_COLON();
    antlr4::tree::TerminalNode *COLUMNS();
    antlr4::tree::TerminalNode *LPAREN();
    std::vector<KeyTypePairContext *> keyTypePair();
    KeyTypePairContext* keyTypePair(size_t i);
    antlr4::tree::TerminalNode *RPAREN();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  TableCreateParamsContext* tableCreateParams();

  class  RetrieveStatementContext : public antlr4::ParserRuleContext {
  public:
    RetrieveStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *RETRIEVE();
    antlr4::tree::TerminalNode *DISCOVERY();
    antlr4::tree::TerminalNode *FROM();
    std::vector<ResourceIdContext *> resourceId();
    ResourceIdContext* resourceId(size_t i);
    antlr4::tree::TerminalNode *NAME();
    antlr4::tree::TerminalNode *EQ();
    antlr4::tree::TerminalNode *TO();
    antlr4::tree::TerminalNode *TO_CACHE();
    std::vector<antlr4::tree::TerminalNode *> STRING();
    antlr4::tree::TerminalNode* STRING(size_t i);
    ServiceCallingStatementContext *serviceCallingStatement();
    antlr4::tree::TerminalNode *LPAREN();
    std::vector<DiscoveryArgContext *> discoveryArg();
    DiscoveryArgContext* discoveryArg(size_t i);
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *WHERE();
    PaginationParamsContext *paginationParams();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  RetrieveStatementContext* retrieveStatement();

  class  DiscoveryArgContext : public antlr4::ParserRuleContext {
  public:
    DiscoveryArgContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *DEPTH();
    antlr4::tree::TerminalNode *COLON();
    antlr4::tree::TerminalNode *INTEGER();
    antlr4::tree::TerminalNode *RESOURCE_TYPES_LPAREN();
    antlr4::tree::TerminalNode *LPAREN();
    std::vector<ResourceTypeNameContext *> resourceTypeName();
    ResourceTypeNameContext* resourceTypeName(size_t i);
    antlr4::tree::TerminalNode *RPAREN();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);
    antlr4::tree::TerminalNode *EXCLUSION();
    ResourceIdContext *resourceId();
    antlr4::tree::TerminalNode *LIMIT();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DiscoveryArgContext* discoveryArg();

  class  PaginationParamsContext : public antlr4::ParserRuleContext {
  public:
    PaginationParamsContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *PAGINATION();
    antlr4::tree::TerminalNode *LPAREN();
    std::vector<PaginationArgContext *> paginationArg();
    PaginationArgContext* paginationArg(size_t i);
    antlr4::tree::TerminalNode *RPAREN();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);
    antlr4::tree::TerminalNode *SQLRETRIEVE();
    antlr4::tree::TerminalNode *SQL_CMD();
    antlr4::tree::TerminalNode *COLON();
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  PaginationParamsContext* paginationParams();

  class  PaginationArgContext : public antlr4::ParserRuleContext {
  public:
    PaginationArgContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *OFFSET();
    antlr4::tree::TerminalNode *COLON();
    antlr4::tree::TerminalNode *INTEGER();
    antlr4::tree::TerminalNode *LENGTHEN();
    antlr4::tree::TerminalNode *ORDER();
    antlr4::tree::TerminalNode *DESCENDING();
    antlr4::tree::TerminalNode *ASCENDING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  PaginationArgContext* paginationArg();

  class  ServiceCallingStatementContext : public antlr4::ParserRuleContext {
  public:
    ServiceCallingStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *SERVICE();
    antlr4::tree::TerminalNode *BASIC_SERVICE();
    antlr4::tree::TerminalNode *LPAREN();
    antlr4::tree::TerminalNode *PATH();
    antlr4::tree::TerminalNode *COLON();
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *RPAREN();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);
    std::vector<ParamsPairContext *> paramsPair();
    ParamsPairContext* paramsPair(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ServiceCallingStatementContext* serviceCallingStatement();

  class  UpdateStatementContext : public antlr4::ParserRuleContext {
  public:
    UpdateStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *UPDATE();
    ResourceIdContext *resourceId();
    CmdArgsContext *cmdArgs();
    antlr4::tree::TerminalNode *WITH_KW();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    std::vector<NamedValueContext *> namedValue();
    NamedValueContext* namedValue(size_t i);
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  UpdateStatementContext* updateStatement();

  class  CmdArgsContext : public antlr4::ParserRuleContext {
  public:
    CmdArgsContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LPAREN();
    std::vector<LiteralValueContext *> literalValue();
    LiteralValueContext* literalValue(size_t i);
    antlr4::tree::TerminalNode *RPAREN();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  CmdArgsContext* cmdArgs();

  class  LiteralValueContext : public antlr4::ParserRuleContext {
  public:
    LiteralValueContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *INTEGER();
    antlr4::tree::TerminalNode *FLOAT();
    antlr4::tree::TerminalNode *TRUE_VAL();
    antlr4::tree::TerminalNode *FALSE_VAL();
    ArrayLiteralContext *arrayLiteral();
    JsonObjectContext *jsonObject();
    DotNameContext *dotName();
    antlr4::tree::TerminalNode *NAME();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  LiteralValueContext* literalValue();

  class  DotNameContext : public antlr4::ParserRuleContext {
  public:
    DotNameContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<antlr4::tree::TerminalNode *> NAME();
    antlr4::tree::TerminalNode* NAME(size_t i);
    std::vector<antlr4::tree::TerminalNode *> DOT();
    antlr4::tree::TerminalNode* DOT(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DotNameContext* dotName();

  class  NamedValueContext : public antlr4::ParserRuleContext {
  public:
    NamedValueContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *NAME();
    antlr4::tree::TerminalNode *COLON();
    LiteralValueContext *literalValue();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  NamedValueContext* namedValue();

  class  ArrayLiteralContext : public antlr4::ParserRuleContext {
  public:
    ArrayLiteralContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LBRACKET();
    std::vector<LiteralValueContext *> literalValue();
    LiteralValueContext* literalValue(size_t i);
    antlr4::tree::TerminalNode *RBRACKET();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ArrayLiteralContext* arrayLiteral();

  class  JsonObjectContext : public antlr4::ParserRuleContext {
  public:
    JsonObjectContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LBRACE();
    std::vector<JsonPairContext *> jsonPair();
    JsonPairContext* jsonPair(size_t i);
    antlr4::tree::TerminalNode *RBRACE();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  JsonObjectContext* jsonObject();

  class  JsonPairContext : public antlr4::ParserRuleContext {
  public:
    JsonPairContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *COLON();
    LiteralValueContext *literalValue();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  JsonPairContext* jsonPair();

  class  DeleteStatementContext : public antlr4::ParserRuleContext {
  public:
    DeleteStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *DELETE();
    antlr4::tree::TerminalNode *RESOURCE();
    ResourceIdContext *resourceId();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DeleteStatementContext* deleteStatement();

  class  CreateSubscriptionStatementContext : public antlr4::ParserRuleContext {
  public:
    CreateSubscriptionStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *CREATE();
    antlr4::tree::TerminalNode *SUBSCRIPTION();
    antlr4::tree::TerminalNode *FROM();
    antlr4::tree::TerminalNode *TO();
    std::vector<ResourceIdContext *> resourceId();
    ResourceIdContext* resourceId(size_t i);
    StatusRefContext *statusRef();
    antlr4::tree::TerminalNode *LPAREN();
    SubscriptionParamsContext *subscriptionParams();
    antlr4::tree::TerminalNode *RPAREN();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  CreateSubscriptionStatementContext* createSubscriptionStatement();

  class  StatusRefContext : public antlr4::ParserRuleContext {
  public:
    StatusRefContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STATUS();
    antlr4::tree::TerminalNode *LPAREN();
    antlr4::tree::TerminalNode *NAME();
    antlr4::tree::TerminalNode *RPAREN();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StatusRefContext* statusRef();

  class  SubscriptionParamsContext : public antlr4::ParserRuleContext {
  public:
    SubscriptionParamsContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *EVENT_TYPE();
    std::vector<antlr4::tree::TerminalNode *> COLON();
    antlr4::tree::TerminalNode* COLON(size_t i);
    antlr4::tree::TerminalNode *LPAREN();
    std::vector<EventTypeContext *> eventType();
    EventTypeContext* eventType(size_t i);
    antlr4::tree::TerminalNode *RPAREN();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);
    antlr4::tree::TerminalNode *NOTIFICATION_CONTENT_TYPE();
    ContentTypeContext *contentType();
    antlr4::tree::TerminalNode *DESCRIPTION();
    StringValContext *stringVal();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  SubscriptionParamsContext* subscriptionParams();

  class  DeleteSubscriptionStatementContext : public antlr4::ParserRuleContext {
  public:
    DeleteSubscriptionStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *DELETE();
    antlr4::tree::TerminalNode *SUBSCRIPTION();
    antlr4::tree::TerminalNode *ON();
    std::vector<ResourceIdContext *> resourceId();
    ResourceIdContext* resourceId(size_t i);
    antlr4::tree::TerminalNode *TO();
    antlr4::tree::TerminalNode *TO_CACHE();
    std::vector<antlr4::tree::TerminalNode *> STRING();
    antlr4::tree::TerminalNode* STRING(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DeleteSubscriptionStatementContext* deleteSubscriptionStatement();

  class  CreateDiscoveryStatementContext : public antlr4::ParserRuleContext {
  public:
    CreateDiscoveryStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *CREATE();
    antlr4::tree::TerminalNode *DISCOVERY();
    antlr4::tree::TerminalNode *LPAREN();
    antlr4::tree::TerminalNode *UUID();
    std::vector<antlr4::tree::TerminalNode *> COLON();
    antlr4::tree::TerminalNode* COLON(size_t i);
    StringValContext *stringVal();
    antlr4::tree::TerminalNode *COMMA();
    antlr4::tree::TerminalNode *CONDITION();
    ConditionStatementContext *conditionStatement();
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *ON();
    ResourceIdContext *resourceId();
    antlr4::tree::TerminalNode *TO();
    antlr4::tree::TerminalNode *SERVICE();
    ServiceNameContext *serviceName();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  CreateDiscoveryStatementContext* createDiscoveryStatement();

  class  DeleteDiscoveryStatementContext : public antlr4::ParserRuleContext {
  public:
    DeleteDiscoveryStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *DELETE();
    antlr4::tree::TerminalNode *DISCOVERY();
    antlr4::tree::TerminalNode *LPAREN();
    antlr4::tree::TerminalNode *UUID();
    antlr4::tree::TerminalNode *COLON();
    StringValContext *stringVal();
    antlr4::tree::TerminalNode *RPAREN();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DeleteDiscoveryStatementContext* deleteDiscoveryStatement();

  class  ConditionStatementContext : public antlr4::ParserRuleContext {
  public:
    ConditionStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<ConditionContext *> condition();
    ConditionContext* condition(size_t i);
    std::vector<antlr4::tree::TerminalNode *> AND();
    antlr4::tree::TerminalNode* AND(size_t i);
    std::vector<antlr4::tree::TerminalNode *> OR();
    antlr4::tree::TerminalNode* OR(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ConditionStatementContext* conditionStatement();

  class  ConditionContext : public antlr4::ParserRuleContext {
  public:
    ConditionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    std::vector<ValueContext *> value();
    ValueContext* value(size_t i);
    antlr4::tree::TerminalNode *EQ();
    antlr4::tree::TerminalNode *LT();
    antlr4::tree::TerminalNode *GT();
    antlr4::tree::TerminalNode *NEQ();
    antlr4::tree::TerminalNode *LPAREN();
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *HAS_CHILDREN();
    antlr4::tree::TerminalNode *HAS_COLUMNS();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ConditionContext* condition();

  class  ServiceStartStatementContext : public antlr4::ParserRuleContext {
  public:
    ServiceStartStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *START();
    ServiceCallingStatementContext *serviceCallingStatement();
    antlr4::tree::TerminalNode *AS();
    ServiceNameContext *serviceName();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ServiceStartStatementContext* serviceStartStatement();

  class  ServiceStopStatementContext : public antlr4::ParserRuleContext {
  public:
    ServiceStopStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STOP();
    antlr4::tree::TerminalNode *SERVICE();
    ServiceNameContext *serviceName();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ServiceStopStatementContext* serviceStopStatement();

  class  CreateResourceTreeStatementContext : public antlr4::ParserRuleContext {
  public:
    CreateResourceTreeStatementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *CREATE();
    antlr4::tree::TerminalNode *RESOURCE_TREE();
    antlr4::tree::TerminalNode *LPAREN();
    antlr4::tree::TerminalNode *PATH();
    std::vector<antlr4::tree::TerminalNode *> COLON();
    antlr4::tree::TerminalNode* COLON(size_t i);
    antlr4::tree::TerminalNode *STRING();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);
    antlr4::tree::TerminalNode *NAME_KW();
    std::vector<StringValContext *> stringVal();
    StringValContext* stringVal(size_t i);
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *TO();
    ResourceIdContext *resourceId();
    std::vector<ValueContext *> value();
    ValueContext* value(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  CreateResourceTreeStatementContext* createResourceTreeStatement();

  class  ResourceIdContext : public antlr4::ParserRuleContext {
  public:
    ResourceIdContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *NAME();
    antlr4::tree::TerminalNode *RESOURCE_ID();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ResourceIdContext* resourceId();

  class  StringValContext : public antlr4::ParserRuleContext {
  public:
    StringValContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *NAME();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StringValContext* stringVal();

  class  BoolValContext : public antlr4::ParserRuleContext {
  public:
    BoolValContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *TRUE_VAL();
    antlr4::tree::TerminalNode *FALSE_VAL();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  BoolValContext* boolVal();

  class  DataTypeContext : public antlr4::ParserRuleContext {
  public:
    DataTypeContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *NAME();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DataTypeContext* dataType();

  class  ResourceTypeNameContext : public antlr4::ParserRuleContext {
  public:
    ResourceTypeNameContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *NAME();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ResourceTypeNameContext* resourceTypeName();

  class  ParamsPairContext : public antlr4::ParserRuleContext {
  public:
    ParamsPairContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *NAME();
    antlr4::tree::TerminalNode *COLON();
    ValueContext *value();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ParamsPairContext* paramsPair();

  class  KeyTypePairContext : public antlr4::ParserRuleContext {
  public:
    KeyTypePairContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *NAME();
    antlr4::tree::TerminalNode *COLON();
    DataTypeContext *dataType();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  KeyTypePairContext* keyTypePair();

  class  ValueContext : public antlr4::ParserRuleContext {
  public:
    ValueContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *INTEGER();
    antlr4::tree::TerminalNode *FLOAT();
    antlr4::tree::TerminalNode *TRUE_VAL();
    antlr4::tree::TerminalNode *FALSE_VAL();
    antlr4::tree::TerminalNode *NAME();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ValueContext* value();

  class  EventTypeContext : public antlr4::ParserRuleContext {
  public:
    EventTypeContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *UPDATED();
    antlr4::tree::TerminalNode *CHILD_CREATE();
    antlr4::tree::TerminalNode *CHILD_DELETE();
    antlr4::tree::TerminalNode *DELETED();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  EventTypeContext* eventType();

  class  ContentTypeContext : public antlr4::ParserRuleContext {
  public:
    ContentTypeContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *MODIFIED_ATTRIBUTE();
    antlr4::tree::TerminalNode *WHOLE_RESOURCE();
    antlr4::tree::TerminalNode *RESOURCE_STRUCTURE_ONLY();
    antlr4::tree::TerminalNode *REFERENCE_ONLY();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ContentTypeContext* contentType();

  class  ServiceNameContext : public antlr4::ParserRuleContext {
  public:
    ServiceNameContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *NAME();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ServiceNameContext* serviceName();


  // By default the static state used to implement the parser is lazily initialized during the first
  // call to the constructor. You can call this function if you wish to initialize the static state
  // ahead of time.
  static void initialize();

private:
};

