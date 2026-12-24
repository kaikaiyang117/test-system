
// Generated from backend/grammar/TestFlowDSL.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"


namespace thesis_dsl {


class  TestFlowDSLParser : public antlr4::Parser {
public:
  enum {
    CASE_KW = 1, PARAM_KW = 2, STAGE_KW = 3, STAGE_SETUP = 4, STAGE_EXEC = 5, 
    STAGE_CLEANUP = 6, SAMPLE_KW = 7, PERIOD_KW = 8, STEP_KW = 9, CALL_KW = 10, 
    FAULT_KW = 11, WAIT_UNTIL_KW = 12, WAIT_KW = 13, TIMEOUT_KW = 14, DRMS_RAW_STMT = 15, 
    DRMS_KW = 16, ASSERT_KW = 17, WITHIN_KW = 18, HOLD_KW = 19, OBSERVE_KW = 20, 
    WINDOW_KW = 21, AFTER_KW = 22, WHEN_KW = 23, DELAY_KW = 24, PARALLEL_KW = 25, 
    IF_KW = 26, ELSE_KW = 27, BUDGET_KW = 28, SYNC_TOL_KW = 29, SUBSCRIBE_KW = 30, 
    LEAD_KW = 31, COVER_KW = 32, UNTIL_COND_KW = 33, TEST_ITEM_KW = 34, 
    OPTIONAL_KW = 35, SIDE_EFFECT_KW = 36, PAIR_KW = 37, GATE_KW = 38, REBIND_KW = 39, 
    READINESS_KW = 40, CONTAINS_KW = 41, ERR_LE_KW = 42, TRUE_KW = 43, FALSE_KW = 44, 
    NULL_KW = 45, ARROW = 46, AND = 47, OR = 48, EQEQ = 49, NEQ = 50, GTE = 51, 
    LTE = 52, EQ = 53, GT = 54, LT = 55, LBRACE = 56, RBRACE = 57, LBRACKET = 58, 
    RBRACKET = 59, LPAREN = 60, RPAREN = 61, COMMA = 62, COLON = 63, SEMI = 64, 
    RESOURCE_PATH = 65, PARAM_DURATION_MS = 66, PARAM_REF = 67, DURATION_MS = 68, 
    FLOAT = 69, INTEGER = 70, STRING = 71, IDENT = 72, WS = 73, HASH_COMMENT = 74, 
    SLASH_COMMENT = 75, DASH_COMMENT = 76, BLOCK_COMMENT = 77
  };

  enum {
    RuleScript = 0, RuleCaseHeader = 1, RuleParamDecl = 2, RuleStageBlock = 3, 
    RuleStageName = 4, RuleStageElement = 5, RuleSampleDecl = 6, RuleTableSubscribeClause = 7, 
    RuleTableSubscribeDecl = 8, RuleRebindDecl = 9, RuleEventWatcherDecl = 10, 
    RuleStageItem = 11, RuleTimeWindowClause = 12, RuleStepModifier = 13, 
    RuleStepStmt = 14, RuleLegacyBranchStmt = 15, RuleParallelBlock = 16, 
    RuleParallelItem = 17, RuleIfBlock = 18, RuleElseClause = 19, RuleActionBody = 20, 
    RuleCallAction = 21, RuleFaultAction = 22, RuleWaitAction = 23, RuleWaitUntilAction = 24, 
    RuleDrmsAction = 25, RuleAssertAction = 26, RuleAssertTiming = 27, RuleObserveClause = 28, 
    RuleConditionExpr = 29, RuleAtomicCondition = 30, RuleCompareOp = 31, 
    RuleNodeList = 32, RuleBracketTarget = 33, RuleNodeRef = 34, RuleStepId = 35, 
    RulePathExpr = 36, RuleDurationVal = 37, RuleScalarNumber = 38, RuleTextValue = 39, 
    RuleJsonObject = 40, RuleJsonPair = 41, RuleJsonKey = 42, RuleJsonValue = 43, 
    RuleJsonArray = 44, RuleLiteralValue = 45
  };

  explicit TestFlowDSLParser(antlr4::TokenStream *input);

  TestFlowDSLParser(antlr4::TokenStream *input, const antlr4::atn::ParserATNSimulatorOptions &options);

  ~TestFlowDSLParser() override;

  std::string getGrammarFileName() const override;

  const antlr4::atn::ATN& getATN() const override;

  const std::vector<std::string>& getRuleNames() const override;

  const antlr4::dfa::Vocabulary& getVocabulary() const override;

  antlr4::atn::SerializedATNView getSerializedATN() const override;


  class ScriptContext;
  class CaseHeaderContext;
  class ParamDeclContext;
  class StageBlockContext;
  class StageNameContext;
  class StageElementContext;
  class SampleDeclContext;
  class TableSubscribeClauseContext;
  class TableSubscribeDeclContext;
  class RebindDeclContext;
  class EventWatcherDeclContext;
  class StageItemContext;
  class TimeWindowClauseContext;
  class StepModifierContext;
  class StepStmtContext;
  class LegacyBranchStmtContext;
  class ParallelBlockContext;
  class ParallelItemContext;
  class IfBlockContext;
  class ElseClauseContext;
  class ActionBodyContext;
  class CallActionContext;
  class FaultActionContext;
  class WaitActionContext;
  class WaitUntilActionContext;
  class DrmsActionContext;
  class AssertActionContext;
  class AssertTimingContext;
  class ObserveClauseContext;
  class ConditionExprContext;
  class AtomicConditionContext;
  class CompareOpContext;
  class NodeListContext;
  class BracketTargetContext;
  class NodeRefContext;
  class StepIdContext;
  class PathExprContext;
  class DurationValContext;
  class ScalarNumberContext;
  class TextValueContext;
  class JsonObjectContext;
  class JsonPairContext;
  class JsonKeyContext;
  class JsonValueContext;
  class JsonArrayContext;
  class LiteralValueContext; 

  class  ScriptContext : public antlr4::ParserRuleContext {
  public:
    ScriptContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *EOF();
    CaseHeaderContext *caseHeader();
    std::vector<ParamDeclContext *> paramDecl();
    ParamDeclContext* paramDecl(size_t i);
    std::vector<StageBlockContext *> stageBlock();
    StageBlockContext* stageBlock(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ScriptContext* script();

  class  CaseHeaderContext : public antlr4::ParserRuleContext {
  public:
    CaseHeaderContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *CASE_KW();
    TextValueContext *textValue();
    antlr4::tree::TerminalNode *SEMI();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  CaseHeaderContext* caseHeader();

  class  ParamDeclContext : public antlr4::ParserRuleContext {
  public:
    ParamDeclContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *PARAM_KW();
    antlr4::tree::TerminalNode *IDENT();
    antlr4::tree::TerminalNode *EQ();
    LiteralValueContext *literalValue();
    JsonArrayContext *jsonArray();
    antlr4::tree::TerminalNode *SEMI();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ParamDeclContext* paramDecl();

  class  StageBlockContext : public antlr4::ParserRuleContext {
  public:
    StageBlockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STAGE_KW();
    StageNameContext *stageName();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    antlr4::tree::TerminalNode *BUDGET_KW();
    DurationValContext *durationVal();
    std::vector<StageElementContext *> stageElement();
    StageElementContext* stageElement(size_t i);
    antlr4::tree::TerminalNode *COLON();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StageBlockContext* stageBlock();

  class  StageNameContext : public antlr4::ParserRuleContext {
  public:
    StageNameContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STAGE_SETUP();
    antlr4::tree::TerminalNode *STAGE_EXEC();
    antlr4::tree::TerminalNode *STAGE_CLEANUP();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StageNameContext* stageName();

  class  StageElementContext : public antlr4::ParserRuleContext {
  public:
    StageElementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    SampleDeclContext *sampleDecl();
    TableSubscribeDeclContext *tableSubscribeDecl();
    RebindDeclContext *rebindDecl();
    EventWatcherDeclContext *eventWatcherDecl();
    StageItemContext *stageItem();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StageElementContext* stageElement();

  class  SampleDeclContext : public antlr4::ParserRuleContext {
  public:
    SampleDeclContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *SAMPLE_KW();
    NodeListContext *nodeList();
    antlr4::tree::TerminalNode *PERIOD_KW();
    DurationValContext *durationVal();
    antlr4::tree::TerminalNode *LBRACE();
    std::vector<antlr4::tree::TerminalNode *> RESOURCE_PATH();
    antlr4::tree::TerminalNode* RESOURCE_PATH(size_t i);
    antlr4::tree::TerminalNode *RBRACE();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);
    antlr4::tree::TerminalNode *COLON();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  SampleDeclContext* sampleDecl();

  class  TableSubscribeClauseContext : public antlr4::ParserRuleContext {
  public:
    TableSubscribeClauseContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    TimeWindowClauseContext *timeWindowClause();
    antlr4::tree::TerminalNode *LEAD_KW();
    DurationValContext *durationVal();
    antlr4::tree::TerminalNode *AFTER_KW();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *COVER_KW();
    antlr4::tree::TerminalNode *PERIOD_KW();
    antlr4::tree::TerminalNode *BUDGET_KW();
    antlr4::tree::TerminalNode *UNTIL_COND_KW();
    ConditionExprContext *conditionExpr();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  TableSubscribeClauseContext* tableSubscribeClause();

  class  TableSubscribeDeclContext : public antlr4::ParserRuleContext {
  public:
    TableSubscribeDeclContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *SUBSCRIBE_KW();
    StepIdContext *stepId();
    NodeListContext *nodeList();
    PathExprContext *pathExpr();
    std::vector<TableSubscribeClauseContext *> tableSubscribeClause();
    TableSubscribeClauseContext* tableSubscribeClause(size_t i);
    antlr4::tree::TerminalNode *SEMI();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  TableSubscribeDeclContext* tableSubscribeDecl();

  class  RebindDeclContext : public antlr4::ParserRuleContext {
  public:
    RebindDeclContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *REBIND_KW();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *WHEN_KW();
    antlr4::tree::TerminalNode *LPAREN();
    std::vector<ConditionExprContext *> conditionExpr();
    ConditionExprContext* conditionExpr(size_t i);
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *PARAM_KW();
    antlr4::tree::TerminalNode *IDENT();
    antlr4::tree::TerminalNode *EQ();
    PathExprContext *pathExpr();
    antlr4::tree::TerminalNode *READINESS_KW();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    antlr4::tree::TerminalNode *SEMI();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  RebindDeclContext* rebindDecl();

  class  EventWatcherDeclContext : public antlr4::ParserRuleContext {
  public:
    EventWatcherDeclContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *WHEN_KW();
    antlr4::tree::TerminalNode *LPAREN();
    ConditionExprContext *conditionExpr();
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *ARROW();
    ActionBodyContext *actionBody();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *DELAY_KW();
    DurationValContext *durationVal();
    BracketTargetContext *bracketTarget();
    antlr4::tree::TerminalNode *SEMI();
    std::vector<StageItemContext *> stageItem();
    StageItemContext* stageItem(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  EventWatcherDeclContext* eventWatcherDecl();

  class  StageItemContext : public antlr4::ParserRuleContext {
  public:
    StageItemContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    StepStmtContext *stepStmt();
    ParallelBlockContext *parallelBlock();
    IfBlockContext *ifBlock();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StageItemContext* stageItem();

  class  TimeWindowClauseContext : public antlr4::ParserRuleContext {
  public:
    TimeWindowClauseContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *WINDOW_KW();
    antlr4::tree::TerminalNode *LBRACKET();
    std::vector<DurationValContext *> durationVal();
    DurationValContext* durationVal(size_t i);
    antlr4::tree::TerminalNode *COMMA();
    antlr4::tree::TerminalNode *RBRACKET();
    antlr4::tree::TerminalNode *AFTER_KW();
    StepIdContext *stepId();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  TimeWindowClauseContext* timeWindowClause();

  class  StepModifierContext : public antlr4::ParserRuleContext {
  public:
    StepModifierContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *TEST_ITEM_KW();
    TextValueContext *textValue();
    antlr4::tree::TerminalNode *OPTIONAL_KW();
    antlr4::tree::TerminalNode *SIDE_EFFECT_KW();
    antlr4::tree::TerminalNode *PAIR_KW();
    antlr4::tree::TerminalNode *GATE_KW();
    antlr4::tree::TerminalNode *LPAREN();
    ConditionExprContext *conditionExpr();
    antlr4::tree::TerminalNode *RPAREN();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StepModifierContext* stepModifier();

  class  StepStmtContext : public antlr4::ParserRuleContext {
  public:
    StepStmtContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STEP_KW();
    StepIdContext *stepId();
    BracketTargetContext *bracketTarget();
    ActionBodyContext *actionBody();
    std::vector<TimeWindowClauseContext *> timeWindowClause();
    TimeWindowClauseContext* timeWindowClause(size_t i);
    std::vector<StepModifierContext *> stepModifier();
    StepModifierContext* stepModifier(size_t i);
    antlr4::tree::TerminalNode *SEMI();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StepStmtContext* stepStmt();

  class  LegacyBranchStmtContext : public antlr4::ParserRuleContext {
  public:
    LegacyBranchStmtContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    BracketTargetContext *bracketTarget();
    ActionBodyContext *actionBody();
    std::vector<TimeWindowClauseContext *> timeWindowClause();
    TimeWindowClauseContext* timeWindowClause(size_t i);
    std::vector<StepModifierContext *> stepModifier();
    StepModifierContext* stepModifier(size_t i);
    antlr4::tree::TerminalNode *SEMI();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  LegacyBranchStmtContext* legacyBranchStmt();

  class  ParallelBlockContext : public antlr4::ParserRuleContext {
  public:
    ParallelBlockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *PARALLEL_KW();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    antlr4::tree::TerminalNode *STRING();
    std::vector<antlr4::tree::TerminalNode *> SYNC_TOL_KW();
    antlr4::tree::TerminalNode* SYNC_TOL_KW(size_t i);
    std::vector<DurationValContext *> durationVal();
    DurationValContext* durationVal(size_t i);
    std::vector<StepModifierContext *> stepModifier();
    StepModifierContext* stepModifier(size_t i);
    std::vector<ParallelItemContext *> parallelItem();
    ParallelItemContext* parallelItem(size_t i);
    antlr4::tree::TerminalNode *COLON();
    std::vector<LegacyBranchStmtContext *> legacyBranchStmt();
    LegacyBranchStmtContext* legacyBranchStmt(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ParallelBlockContext* parallelBlock();

  class  ParallelItemContext : public antlr4::ParserRuleContext {
  public:
    ParallelItemContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    StepStmtContext *stepStmt();
    LegacyBranchStmtContext *legacyBranchStmt();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ParallelItemContext* parallelItem();

  class  IfBlockContext : public antlr4::ParserRuleContext {
  public:
    IfBlockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *IF_KW();
    antlr4::tree::TerminalNode *LPAREN();
    ConditionExprContext *conditionExpr();
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    StepIdContext *stepId();
    std::vector<StageItemContext *> stageItem();
    StageItemContext* stageItem(size_t i);
    ElseClauseContext *elseClause();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  IfBlockContext* ifBlock();

  class  ElseClauseContext : public antlr4::ParserRuleContext {
  public:
    ElseClauseContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *ELSE_KW();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    std::vector<StageItemContext *> stageItem();
    StageItemContext* stageItem(size_t i);
    IfBlockContext *ifBlock();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ElseClauseContext* elseClause();

  class  ActionBodyContext : public antlr4::ParserRuleContext {
  public:
    ActionBodyContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    CallActionContext *callAction();
    FaultActionContext *faultAction();
    WaitActionContext *waitAction();
    WaitUntilActionContext *waitUntilAction();
    DrmsActionContext *drmsAction();
    AssertActionContext *assertAction();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ActionBodyContext* actionBody();

  class  CallActionContext : public antlr4::ParserRuleContext {
  public:
    CallActionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *CALL_KW();
    PathExprContext *pathExpr();
    JsonObjectContext *jsonObject();
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  CallActionContext* callAction();

  class  FaultActionContext : public antlr4::ParserRuleContext {
  public:
    FaultActionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *FAULT_KW();
    PathExprContext *pathExpr();
    JsonObjectContext *jsonObject();
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  FaultActionContext* faultAction();

  class  WaitActionContext : public antlr4::ParserRuleContext {
  public:
    WaitActionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *WAIT_KW();
    DurationValContext *durationVal();
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  WaitActionContext* waitAction();

  class  WaitUntilActionContext : public antlr4::ParserRuleContext {
  public:
    WaitUntilActionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *WAIT_UNTIL_KW();
    PathExprContext *pathExpr();
    CompareOpContext *compareOp();
    LiteralValueContext *literalValue();
    antlr4::tree::TerminalNode *TIMEOUT_KW();
    DurationValContext *durationVal();
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  WaitUntilActionContext* waitUntilAction();

  class  DrmsActionContext : public antlr4::ParserRuleContext {
  public:
    DrmsActionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *DRMS_RAW_STMT();
    antlr4::tree::TerminalNode *DRMS_KW();
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *COLON();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DrmsActionContext* drmsAction();

  class  AssertActionContext : public antlr4::ParserRuleContext {
  public:
    AssertActionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *ASSERT_KW();
    ConditionExprContext *conditionExpr();
    AssertTimingContext *assertTiming();
    ObserveClauseContext *observeClause();
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AssertActionContext* assertAction();

  class  AssertTimingContext : public antlr4::ParserRuleContext {
  public:
    AssertTimingContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *WITHIN_KW();
    DurationValContext *durationVal();
    antlr4::tree::TerminalNode *HOLD_KW();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AssertTimingContext* assertTiming();

  class  ObserveClauseContext : public antlr4::ParserRuleContext {
  public:
    ObserveClauseContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *OBSERVE_KW();
    DurationValContext *durationVal();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ObserveClauseContext* observeClause();

  class  ConditionExprContext : public antlr4::ParserRuleContext {
  public:
    ConditionExprContext(antlr4::ParserRuleContext *parent, size_t invokingState);
   
    ConditionExprContext() = default;
    void copyFrom(ConditionExprContext *context);
    using antlr4::ParserRuleContext::copyFrom;

    virtual size_t getRuleIndex() const override;

   
  };

  class  CondOrContext : public ConditionExprContext {
  public:
    CondOrContext(ConditionExprContext *ctx);

    std::vector<ConditionExprContext *> conditionExpr();
    ConditionExprContext* conditionExpr(size_t i);
    antlr4::tree::TerminalNode *OR();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  class  CondAndContext : public ConditionExprContext {
  public:
    CondAndContext(ConditionExprContext *ctx);

    std::vector<ConditionExprContext *> conditionExpr();
    ConditionExprContext* conditionExpr(size_t i);
    antlr4::tree::TerminalNode *AND();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  class  CondAtomContext : public ConditionExprContext {
  public:
    CondAtomContext(ConditionExprContext *ctx);

    AtomicConditionContext *atomicCondition();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  class  CondParenContext : public ConditionExprContext {
  public:
    CondParenContext(ConditionExprContext *ctx);

    antlr4::tree::TerminalNode *LPAREN();
    ConditionExprContext *conditionExpr();
    antlr4::tree::TerminalNode *RPAREN();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  ConditionExprContext* conditionExpr();
  ConditionExprContext* conditionExpr(int precedence);
  class  AtomicConditionContext : public antlr4::ParserRuleContext {
  public:
    AtomicConditionContext(antlr4::ParserRuleContext *parent, size_t invokingState);
   
    AtomicConditionContext() = default;
    void copyFrom(AtomicConditionContext *context);
    using antlr4::ParserRuleContext::copyFrom;

    virtual size_t getRuleIndex() const override;

   
  };

  class  CondAbsDiffContext : public AtomicConditionContext {
  public:
    CondAbsDiffContext(AtomicConditionContext *ctx);

    std::vector<PathExprContext *> pathExpr();
    PathExprContext* pathExpr(size_t i);
    antlr4::tree::TerminalNode *ERR_LE_KW();
    antlr4::tree::TerminalNode *COLON();
    ScalarNumberContext *scalarNumber();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  class  CondCompareContext : public AtomicConditionContext {
  public:
    CondCompareContext(AtomicConditionContext *ctx);

    PathExprContext *pathExpr();
    CompareOpContext *compareOp();
    LiteralValueContext *literalValue();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  AtomicConditionContext* atomicCondition();

  class  CompareOpContext : public antlr4::ParserRuleContext {
  public:
    CompareOpContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *EQEQ();
    antlr4::tree::TerminalNode *EQ();
    antlr4::tree::TerminalNode *NEQ();
    antlr4::tree::TerminalNode *GTE();
    antlr4::tree::TerminalNode *LTE();
    antlr4::tree::TerminalNode *GT();
    antlr4::tree::TerminalNode *LT();
    antlr4::tree::TerminalNode *CONTAINS_KW();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  CompareOpContext* compareOp();

  class  NodeListContext : public antlr4::ParserRuleContext {
  public:
    NodeListContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LBRACKET();
    std::vector<NodeRefContext *> nodeRef();
    NodeRefContext* nodeRef(size_t i);
    antlr4::tree::TerminalNode *RBRACKET();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  NodeListContext* nodeList();

  class  BracketTargetContext : public antlr4::ParserRuleContext {
  public:
    BracketTargetContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LBRACKET();
    std::vector<NodeRefContext *> nodeRef();
    NodeRefContext* nodeRef(size_t i);
    antlr4::tree::TerminalNode *RBRACKET();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  BracketTargetContext* bracketTarget();

  class  NodeRefContext : public antlr4::ParserRuleContext {
  public:
    NodeRefContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *IDENT();
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *PARAM_REF();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  NodeRefContext* nodeRef();

  class  StepIdContext : public antlr4::ParserRuleContext {
  public:
    StepIdContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *IDENT();
    antlr4::tree::TerminalNode *INTEGER();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StepIdContext* stepId();

  class  PathExprContext : public antlr4::ParserRuleContext {
  public:
    PathExprContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *RESOURCE_PATH();
    antlr4::tree::TerminalNode *PARAM_REF();
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  PathExprContext* pathExpr();

  class  DurationValContext : public antlr4::ParserRuleContext {
  public:
    DurationValContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *DURATION_MS();
    antlr4::tree::TerminalNode *PARAM_DURATION_MS();
    antlr4::tree::TerminalNode *PARAM_REF();
    antlr4::tree::TerminalNode *INTEGER();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  DurationValContext* durationVal();

  class  ScalarNumberContext : public antlr4::ParserRuleContext {
  public:
    ScalarNumberContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *FLOAT();
    antlr4::tree::TerminalNode *INTEGER();
    antlr4::tree::TerminalNode *PARAM_REF();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ScalarNumberContext* scalarNumber();

  class  TextValueContext : public antlr4::ParserRuleContext {
  public:
    TextValueContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *IDENT();
    antlr4::tree::TerminalNode *PARAM_REF();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  TextValueContext* textValue();

  class  JsonObjectContext : public antlr4::ParserRuleContext {
  public:
    JsonObjectContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    std::vector<JsonPairContext *> jsonPair();
    JsonPairContext* jsonPair(size_t i);
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  JsonObjectContext* jsonObject();

  class  JsonPairContext : public antlr4::ParserRuleContext {
  public:
    JsonPairContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    JsonKeyContext *jsonKey();
    antlr4::tree::TerminalNode *COLON();
    JsonValueContext *jsonValue();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  JsonPairContext* jsonPair();

  class  JsonKeyContext : public antlr4::ParserRuleContext {
  public:
    JsonKeyContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *IDENT();
    antlr4::tree::TerminalNode *CASE_KW();
    antlr4::tree::TerminalNode *PARAM_KW();
    antlr4::tree::TerminalNode *STAGE_KW();
    antlr4::tree::TerminalNode *SAMPLE_KW();
    antlr4::tree::TerminalNode *PERIOD_KW();
    antlr4::tree::TerminalNode *STEP_KW();
    antlr4::tree::TerminalNode *TIMEOUT_KW();
    antlr4::tree::TerminalNode *DELAY_KW();
    antlr4::tree::TerminalNode *CONTAINS_KW();
    antlr4::tree::TerminalNode *OBSERVE_KW();
    antlr4::tree::TerminalNode *WINDOW_KW();
    antlr4::tree::TerminalNode *AFTER_KW();
    antlr4::tree::TerminalNode *BUDGET_KW();
    antlr4::tree::TerminalNode *SYNC_TOL_KW();
    antlr4::tree::TerminalNode *SUBSCRIBE_KW();
    antlr4::tree::TerminalNode *LEAD_KW();
    antlr4::tree::TerminalNode *COVER_KW();
    antlr4::tree::TerminalNode *UNTIL_COND_KW();
    antlr4::tree::TerminalNode *TEST_ITEM_KW();
    antlr4::tree::TerminalNode *OPTIONAL_KW();
    antlr4::tree::TerminalNode *SIDE_EFFECT_KW();
    antlr4::tree::TerminalNode *PAIR_KW();
    antlr4::tree::TerminalNode *GATE_KW();
    antlr4::tree::TerminalNode *REBIND_KW();
    antlr4::tree::TerminalNode *READINESS_KW();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  JsonKeyContext* jsonKey();

  class  JsonValueContext : public antlr4::ParserRuleContext {
  public:
    JsonValueContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *FLOAT();
    antlr4::tree::TerminalNode *INTEGER();
    antlr4::tree::TerminalNode *TRUE_KW();
    antlr4::tree::TerminalNode *FALSE_KW();
    antlr4::tree::TerminalNode *NULL_KW();
    antlr4::tree::TerminalNode *PARAM_REF();
    antlr4::tree::TerminalNode *DURATION_MS();
    antlr4::tree::TerminalNode *PARAM_DURATION_MS();
    antlr4::tree::TerminalNode *RESOURCE_PATH();
    JsonObjectContext *jsonObject();
    JsonArrayContext *jsonArray();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  JsonValueContext* jsonValue();

  class  JsonArrayContext : public antlr4::ParserRuleContext {
  public:
    JsonArrayContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LBRACKET();
    antlr4::tree::TerminalNode *RBRACKET();
    std::vector<JsonValueContext *> jsonValue();
    JsonValueContext* jsonValue(size_t i);
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  JsonArrayContext* jsonArray();

  class  LiteralValueContext : public antlr4::ParserRuleContext {
  public:
    LiteralValueContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *FLOAT();
    antlr4::tree::TerminalNode *INTEGER();
    antlr4::tree::TerminalNode *TRUE_KW();
    antlr4::tree::TerminalNode *FALSE_KW();
    antlr4::tree::TerminalNode *NULL_KW();
    antlr4::tree::TerminalNode *PARAM_REF();
    antlr4::tree::TerminalNode *DURATION_MS();
    antlr4::tree::TerminalNode *PARAM_DURATION_MS();
    antlr4::tree::TerminalNode *RESOURCE_PATH();
    antlr4::tree::TerminalNode *IDENT();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  LiteralValueContext* literalValue();


  bool sempred(antlr4::RuleContext *_localctx, size_t ruleIndex, size_t predicateIndex) override;

  bool conditionExprSempred(ConditionExprContext *_localctx, size_t predicateIndex);

  // By default the static state used to implement the parser is lazily initialized during the first
  // call to the constructor. You can call this function if you wish to initialize the static state
  // ahead of time.
  static void initialize();

private:
};

}  // namespace thesis_dsl
