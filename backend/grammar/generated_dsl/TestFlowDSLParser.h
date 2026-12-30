
// Generated from backend/grammar/TestFlowDSL.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"


namespace thesis_dsl {


class  TestFlowDSLParser : public antlr4::Parser {
public:
  enum {
    CASE_KW = 1, ROLE_KW = 2, PARAM_KW = 3, SETUP_KW = 4, PHASE_KW = 5, 
    CLEANUP_KW = 6, BUDGET_KW = 7, TARGET_KW = 8, HOST_KW = 9, SUBSCRIBE_KW = 10, 
    FROM_KW = 11, PERIOD_KW = 12, START_KW = 13, BEFORE_KW = 14, DURATION_KW = 15, 
    SETUP_BUDGET_KW = 16, UNTIL_KW = 17, WHEN_KW = 18, DELAY_KW = 19, RETRIEVE_KW = 20, 
    TASK_KW = 21, ON_KW = 22, WINDOW_KW = 23, AFTER_KW = 24, SYNC_KW = 25, 
    ITEM_KW = 26, EXEC_KW = 27, WITH_KW = 28, GUARD_KW = 29, WAIT_KW = 30, 
    TIMEOUT_KW = 31, ASSERT_KW = 32, WITHIN_KW = 33, HOLD_KW = 34, OBSERVE_KW = 35, 
    PARALLEL_KW = 36, IF_KW = 37, ELSE_KW = 38, OPTIONAL_KW = 39, ABS_DIFF_KW = 40, 
    CONTAINS_KW = 41, TRUE_KW = 42, FALSE_KW = 43, NULL_KW = 44, AND = 45, 
    OR = 46, EQEQ = 47, NEQ = 48, GTE = 49, LTE = 50, EQ = 51, GT = 52, 
    LT = 53, LBRACE = 54, RBRACE = 55, LBRACKET = 56, RBRACKET = 57, LPAREN = 58, 
    RPAREN = 59, COMMA = 60, COLON = 61, SEMI = 62, RESOURCE_PATH = 63, 
    PARAM_DURATION_LIT = 64, PARAM_REF = 65, DURATION_LIT = 66, FLOAT = 67, 
    INTEGER = 68, STRING = 69, IDENT = 70, WS = 71, DASH_COMMENT = 72, HASH_COMMENT = 73, 
    SLASH_COMMENT = 74, BLOCK_COMMENT = 75
  };

  enum {
    RuleScript = 0, RuleCaseHeader = 1, RuleTopElement = 2, RuleRoleDecl = 3, 
    RuleParamDecl = 4, RuleSetupBlock = 5, RulePhaseBlock = 6, RuleCleanupBlock = 7, 
    RulePhaseClause = 8, RulePhaseElement = 9, RuleSubscribeDecl = 10, RuleSubscribeTargets = 11, 
    RuleSubClause = 12, RuleWhenDecl = 13, RuleFlowStmt = 14, RuleRetrieveAssignStmt = 15, 
    RuleTaskBlock = 16, RuleTaskClause = 17, RuleNodeTarget = 18, RuleNodeRef = 19, 
    RuleLocalOp = 20, RuleWaitStmt = 21, RuleAssertStmt = 22, RuleAssertClause = 23, 
    RuleParallelBlock = 24, RuleParallelClause = 25, RuleIfBlock = 26, RuleElseClause = 27, 
    RuleOptionalBlock = 28, RuleConditionExpr = 29, RuleAtomicCondition = 30, 
    RuleExprOperand = 31, RuleCompareOp = 32, RuleStepId = 33, RulePathExpr = 34, 
    RuleDurationVal = 35, RuleScalarNumber = 36, RuleJsonObject = 37, RuleJsonPair = 38, 
    RuleJsonKey = 39, RuleJsonValue = 40, RuleJsonArray = 41, RuleLiteralValue = 42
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
  class TopElementContext;
  class RoleDeclContext;
  class ParamDeclContext;
  class SetupBlockContext;
  class PhaseBlockContext;
  class CleanupBlockContext;
  class PhaseClauseContext;
  class PhaseElementContext;
  class SubscribeDeclContext;
  class SubscribeTargetsContext;
  class SubClauseContext;
  class WhenDeclContext;
  class FlowStmtContext;
  class RetrieveAssignStmtContext;
  class TaskBlockContext;
  class TaskClauseContext;
  class NodeTargetContext;
  class NodeRefContext;
  class LocalOpContext;
  class WaitStmtContext;
  class AssertStmtContext;
  class AssertClauseContext;
  class ParallelBlockContext;
  class ParallelClauseContext;
  class IfBlockContext;
  class ElseClauseContext;
  class OptionalBlockContext;
  class ConditionExprContext;
  class AtomicConditionContext;
  class ExprOperandContext;
  class CompareOpContext;
  class StepIdContext;
  class PathExprContext;
  class DurationValContext;
  class ScalarNumberContext;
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
    std::vector<TopElementContext *> topElement();
    TopElementContext* topElement(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ScriptContext* script();

  class  CaseHeaderContext : public antlr4::ParserRuleContext {
  public:
    CaseHeaderContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *CASE_KW();
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *SEMI();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  CaseHeaderContext* caseHeader();

  class  TopElementContext : public antlr4::ParserRuleContext {
  public:
    TopElementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    RoleDeclContext *roleDecl();
    ParamDeclContext *paramDecl();
    SubscribeDeclContext *subscribeDecl();
    SetupBlockContext *setupBlock();
    PhaseBlockContext *phaseBlock();
    CleanupBlockContext *cleanupBlock();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  TopElementContext* topElement();

  class  RoleDeclContext : public antlr4::ParserRuleContext {
  public:
    RoleDeclContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *ROLE_KW();
    antlr4::tree::TerminalNode *IDENT();
    antlr4::tree::TerminalNode *EQ();
    antlr4::tree::TerminalNode *STRING();
    JsonArrayContext *jsonArray();
    antlr4::tree::TerminalNode *SEMI();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  RoleDeclContext* roleDecl();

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

  class  SetupBlockContext : public antlr4::ParserRuleContext {
  public:
    SetupBlockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *SETUP_KW();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    std::vector<PhaseClauseContext *> phaseClause();
    PhaseClauseContext* phaseClause(size_t i);
    std::vector<PhaseElementContext *> phaseElement();
    PhaseElementContext* phaseElement(size_t i);
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  SetupBlockContext* setupBlock();

  class  PhaseBlockContext : public antlr4::ParserRuleContext {
  public:
    PhaseBlockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *PHASE_KW();
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    std::vector<PhaseClauseContext *> phaseClause();
    PhaseClauseContext* phaseClause(size_t i);
    std::vector<PhaseElementContext *> phaseElement();
    PhaseElementContext* phaseElement(size_t i);
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  PhaseBlockContext* phaseBlock();

  class  CleanupBlockContext : public antlr4::ParserRuleContext {
  public:
    CleanupBlockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *CLEANUP_KW();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    std::vector<PhaseClauseContext *> phaseClause();
    PhaseClauseContext* phaseClause(size_t i);
    std::vector<PhaseElementContext *> phaseElement();
    PhaseElementContext* phaseElement(size_t i);
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  CleanupBlockContext* cleanupBlock();

  class  PhaseClauseContext : public antlr4::ParserRuleContext {
  public:
    PhaseClauseContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *BUDGET_KW();
    DurationValContext *durationVal();
    antlr4::tree::TerminalNode *TARGET_KW();
    antlr4::tree::TerminalNode *ROLE_KW();
    antlr4::tree::TerminalNode *HOST_KW();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  PhaseClauseContext* phaseClause();

  class  PhaseElementContext : public antlr4::ParserRuleContext {
  public:
    PhaseElementContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    SubscribeDeclContext *subscribeDecl();
    WhenDeclContext *whenDecl();
    FlowStmtContext *flowStmt();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  PhaseElementContext* phaseElement();

  class  SubscribeDeclContext : public antlr4::ParserRuleContext {
  public:
    SubscribeDeclContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *SUBSCRIBE_KW();
    antlr4::tree::TerminalNode *FROM_KW();
    SubscribeTargetsContext *subscribeTargets();
    StepIdContext *stepId();
    std::vector<SubClauseContext *> subClause();
    SubClauseContext* subClause(size_t i);
    antlr4::tree::TerminalNode *SEMI();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  SubscribeDeclContext* subscribeDecl();

  class  SubscribeTargetsContext : public antlr4::ParserRuleContext {
  public:
    SubscribeTargetsContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LBRACE();
    std::vector<PathExprContext *> pathExpr();
    PathExprContext* pathExpr(size_t i);
    antlr4::tree::TerminalNode *RBRACE();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  SubscribeTargetsContext* subscribeTargets();

  class  SubClauseContext : public antlr4::ParserRuleContext {
  public:
    SubClauseContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *PERIOD_KW();
    std::vector<DurationValContext *> durationVal();
    DurationValContext* durationVal(size_t i);
    antlr4::tree::TerminalNode *START_KW();
    antlr4::tree::TerminalNode *BEFORE_KW();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *DURATION_KW();
    antlr4::tree::TerminalNode *SETUP_BUDGET_KW();
    antlr4::tree::TerminalNode *WINDOW_KW();
    antlr4::tree::TerminalNode *LBRACKET();
    antlr4::tree::TerminalNode *COMMA();
    antlr4::tree::TerminalNode *RBRACKET();
    antlr4::tree::TerminalNode *AFTER_KW();
    antlr4::tree::TerminalNode *UNTIL_KW();
    antlr4::tree::TerminalNode *LPAREN();
    ConditionExprContext *conditionExpr();
    antlr4::tree::TerminalNode *RPAREN();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  SubClauseContext* subClause();

  class  WhenDeclContext : public antlr4::ParserRuleContext {
  public:
    WhenDeclContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *WHEN_KW();
    antlr4::tree::TerminalNode *LPAREN();
    ConditionExprContext *conditionExpr();
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *DELAY_KW();
    DurationValContext *durationVal();
    std::vector<FlowStmtContext *> flowStmt();
    FlowStmtContext* flowStmt(size_t i);
    antlr4::tree::TerminalNode *COMMA();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  WhenDeclContext* whenDecl();

  class  FlowStmtContext : public antlr4::ParserRuleContext {
  public:
    FlowStmtContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    RetrieveAssignStmtContext *retrieveAssignStmt();
    TaskBlockContext *taskBlock();
    AssertStmtContext *assertStmt();
    WaitStmtContext *waitStmt();
    ParallelBlockContext *parallelBlock();
    IfBlockContext *ifBlock();
    OptionalBlockContext *optionalBlock();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  FlowStmtContext* flowStmt();

  class  RetrieveAssignStmtContext : public antlr4::ParserRuleContext {
  public:
    RetrieveAssignStmtContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *IDENT();
    antlr4::tree::TerminalNode *EQ();
    antlr4::tree::TerminalNode *RETRIEVE_KW();
    PathExprContext *pathExpr();
    antlr4::tree::TerminalNode *SEMI();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  RetrieveAssignStmtContext* retrieveAssignStmt();

  class  TaskBlockContext : public antlr4::ParserRuleContext {
  public:
    TaskBlockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *TASK_KW();
    antlr4::tree::TerminalNode *ON_KW();
    NodeTargetContext *nodeTarget();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    StepIdContext *stepId();
    std::vector<TaskClauseContext *> taskClause();
    TaskClauseContext* taskClause(size_t i);
    std::vector<LocalOpContext *> localOp();
    LocalOpContext* localOp(size_t i);
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  TaskBlockContext* taskBlock();

  class  TaskClauseContext : public antlr4::ParserRuleContext {
  public:
    TaskClauseContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *WINDOW_KW();
    antlr4::tree::TerminalNode *LBRACKET();
    std::vector<DurationValContext *> durationVal();
    DurationValContext* durationVal(size_t i);
    antlr4::tree::TerminalNode *COMMA();
    antlr4::tree::TerminalNode *RBRACKET();
    antlr4::tree::TerminalNode *AFTER_KW();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *SYNC_KW();
    antlr4::tree::TerminalNode *LTE();
    antlr4::tree::TerminalNode *ITEM_KW();
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  TaskClauseContext* taskClause();

  class  NodeTargetContext : public antlr4::ParserRuleContext {
  public:
    NodeTargetContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *LBRACKET();
    std::vector<NodeRefContext *> nodeRef();
    NodeRefContext* nodeRef(size_t i);
    antlr4::tree::TerminalNode *RBRACKET();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  NodeTargetContext* nodeTarget();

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

  class  LocalOpContext : public antlr4::ParserRuleContext {
  public:
    LocalOpContext(antlr4::ParserRuleContext *parent, size_t invokingState);
   
    LocalOpContext() = default;
    void copyFrom(LocalOpContext *context);
    using antlr4::ParserRuleContext::copyFrom;

    virtual size_t getRuleIndex() const override;

   
  };

  class  LocalExecOpContext : public LocalOpContext {
  public:
    LocalExecOpContext(LocalOpContext *ctx);

    antlr4::tree::TerminalNode *EXEC_KW();
    PathExprContext *pathExpr();
    antlr4::tree::TerminalNode *WITH_KW();
    JsonObjectContext *jsonObject();
    antlr4::tree::TerminalNode *GUARD_KW();
    antlr4::tree::TerminalNode *LPAREN();
    ConditionExprContext *conditionExpr();
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *SEMI();
    antlr4::tree::TerminalNode *COMMA();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  class  LocalWaitOpContext : public LocalOpContext {
  public:
    LocalWaitOpContext(LocalOpContext *ctx);

    antlr4::tree::TerminalNode *WAIT_KW();
    DurationValContext *durationVal();
    antlr4::tree::TerminalNode *SEMI();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  LocalOpContext* localOp();

  class  WaitStmtContext : public antlr4::ParserRuleContext {
  public:
    WaitStmtContext(antlr4::ParserRuleContext *parent, size_t invokingState);
   
    WaitStmtContext() = default;
    void copyFrom(WaitStmtContext *context);
    using antlr4::ParserRuleContext::copyFrom;

    virtual size_t getRuleIndex() const override;

   
  };

  class  WaitCondStmtContext : public WaitStmtContext {
  public:
    WaitCondStmtContext(WaitStmtContext *ctx);

    antlr4::tree::TerminalNode *WAIT_KW();
    antlr4::tree::TerminalNode *LPAREN();
    ConditionExprContext *conditionExpr();
    antlr4::tree::TerminalNode *RPAREN();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *TIMEOUT_KW();
    DurationValContext *durationVal();
    antlr4::tree::TerminalNode *SEMI();
    antlr4::tree::TerminalNode *COMMA();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  class  WaitFixedStmtContext : public WaitStmtContext {
  public:
    WaitFixedStmtContext(WaitStmtContext *ctx);

    antlr4::tree::TerminalNode *WAIT_KW();
    DurationValContext *durationVal();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *SEMI();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  WaitStmtContext* waitStmt();

  class  AssertStmtContext : public antlr4::ParserRuleContext {
  public:
    AssertStmtContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *ASSERT_KW();
    antlr4::tree::TerminalNode *LPAREN();
    ConditionExprContext *conditionExpr();
    antlr4::tree::TerminalNode *RPAREN();
    StepIdContext *stepId();
    std::vector<AssertClauseContext *> assertClause();
    AssertClauseContext* assertClause(size_t i);
    antlr4::tree::TerminalNode *SEMI();
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AssertStmtContext* assertStmt();

  class  AssertClauseContext : public antlr4::ParserRuleContext {
  public:
    AssertClauseContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *AFTER_KW();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *WITHIN_KW();
    DurationValContext *durationVal();
    antlr4::tree::TerminalNode *HOLD_KW();
    antlr4::tree::TerminalNode *OBSERVE_KW();
    antlr4::tree::TerminalNode *ITEM_KW();
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  AssertClauseContext* assertClause();

  class  ParallelBlockContext : public antlr4::ParserRuleContext {
  public:
    ParallelBlockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *PARALLEL_KW();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *STRING();
    std::vector<ParallelClauseContext *> parallelClause();
    ParallelClauseContext* parallelClause(size_t i);
    std::vector<FlowStmtContext *> flowStmt();
    FlowStmtContext* flowStmt(size_t i);
    std::vector<antlr4::tree::TerminalNode *> COMMA();
    antlr4::tree::TerminalNode* COMMA(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ParallelBlockContext* parallelBlock();

  class  ParallelClauseContext : public antlr4::ParserRuleContext {
  public:
    ParallelClauseContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *SYNC_KW();
    antlr4::tree::TerminalNode *LTE();
    std::vector<DurationValContext *> durationVal();
    DurationValContext* durationVal(size_t i);
    antlr4::tree::TerminalNode *WINDOW_KW();
    antlr4::tree::TerminalNode *LBRACKET();
    antlr4::tree::TerminalNode *COMMA();
    antlr4::tree::TerminalNode *RBRACKET();
    antlr4::tree::TerminalNode *AFTER_KW();
    StepIdContext *stepId();
    antlr4::tree::TerminalNode *ITEM_KW();
    antlr4::tree::TerminalNode *STRING();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ParallelClauseContext* parallelClause();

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
    std::vector<FlowStmtContext *> flowStmt();
    FlowStmtContext* flowStmt(size_t i);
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
    std::vector<FlowStmtContext *> flowStmt();
    FlowStmtContext* flowStmt(size_t i);
    IfBlockContext *ifBlock();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ElseClauseContext* elseClause();

  class  OptionalBlockContext : public antlr4::ParserRuleContext {
  public:
    OptionalBlockContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *OPTIONAL_KW();
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *LBRACE();
    antlr4::tree::TerminalNode *RBRACE();
    StepIdContext *stepId();
    std::vector<FlowStmtContext *> flowStmt();
    FlowStmtContext* flowStmt(size_t i);


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  OptionalBlockContext* optionalBlock();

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

    antlr4::tree::TerminalNode *ABS_DIFF_KW();
    antlr4::tree::TerminalNode *LPAREN();
    std::vector<ExprOperandContext *> exprOperand();
    ExprOperandContext* exprOperand(size_t i);
    antlr4::tree::TerminalNode *COMMA();
    antlr4::tree::TerminalNode *RPAREN();
    antlr4::tree::TerminalNode *LTE();
    ScalarNumberContext *scalarNumber();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  class  CondCompareContext : public AtomicConditionContext {
  public:
    CondCompareContext(AtomicConditionContext *ctx);

    PathExprContext *pathExpr();
    CompareOpContext *compareOp();
    ExprOperandContext *exprOperand();

    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
  };

  AtomicConditionContext* atomicCondition();

  class  ExprOperandContext : public antlr4::ParserRuleContext {
  public:
    ExprOperandContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    PathExprContext *pathExpr();
    LiteralValueContext *literalValue();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ExprOperandContext* exprOperand();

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

  class  StepIdContext : public antlr4::ParserRuleContext {
  public:
    StepIdContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *IDENT();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  StepIdContext* stepId();

  class  PathExprContext : public antlr4::ParserRuleContext {
  public:
    PathExprContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *RESOURCE_PATH();
    antlr4::tree::TerminalNode *PARAM_REF();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  PathExprContext* pathExpr();

  class  DurationValContext : public antlr4::ParserRuleContext {
  public:
    DurationValContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *DURATION_LIT();
    antlr4::tree::TerminalNode *PARAM_DURATION_LIT();
    antlr4::tree::TerminalNode *PARAM_REF();
    antlr4::tree::TerminalNode *IDENT();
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
    antlr4::tree::TerminalNode *IDENT();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  ScalarNumberContext* scalarNumber();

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
    antlr4::tree::TerminalNode *ROLE_KW();
    antlr4::tree::TerminalNode *PARAM_KW();
    antlr4::tree::TerminalNode *SETUP_KW();
    antlr4::tree::TerminalNode *PHASE_KW();
    antlr4::tree::TerminalNode *CLEANUP_KW();
    antlr4::tree::TerminalNode *BUDGET_KW();
    antlr4::tree::TerminalNode *TARGET_KW();
    antlr4::tree::TerminalNode *HOST_KW();
    antlr4::tree::TerminalNode *SUBSCRIBE_KW();
    antlr4::tree::TerminalNode *FROM_KW();
    antlr4::tree::TerminalNode *PERIOD_KW();
    antlr4::tree::TerminalNode *START_KW();
    antlr4::tree::TerminalNode *BEFORE_KW();
    antlr4::tree::TerminalNode *DURATION_KW();
    antlr4::tree::TerminalNode *SETUP_BUDGET_KW();
    antlr4::tree::TerminalNode *UNTIL_KW();
    antlr4::tree::TerminalNode *WHEN_KW();
    antlr4::tree::TerminalNode *DELAY_KW();
    antlr4::tree::TerminalNode *RETRIEVE_KW();
    antlr4::tree::TerminalNode *TASK_KW();
    antlr4::tree::TerminalNode *ON_KW();
    antlr4::tree::TerminalNode *WINDOW_KW();
    antlr4::tree::TerminalNode *AFTER_KW();
    antlr4::tree::TerminalNode *SYNC_KW();
    antlr4::tree::TerminalNode *ITEM_KW();
    antlr4::tree::TerminalNode *EXEC_KW();
    antlr4::tree::TerminalNode *WITH_KW();
    antlr4::tree::TerminalNode *GUARD_KW();
    antlr4::tree::TerminalNode *WAIT_KW();
    antlr4::tree::TerminalNode *TIMEOUT_KW();
    antlr4::tree::TerminalNode *ASSERT_KW();
    antlr4::tree::TerminalNode *WITHIN_KW();
    antlr4::tree::TerminalNode *HOLD_KW();
    antlr4::tree::TerminalNode *OBSERVE_KW();
    antlr4::tree::TerminalNode *PARALLEL_KW();
    antlr4::tree::TerminalNode *IF_KW();
    antlr4::tree::TerminalNode *ELSE_KW();
    antlr4::tree::TerminalNode *OPTIONAL_KW();
    antlr4::tree::TerminalNode *ABS_DIFF_KW();
    antlr4::tree::TerminalNode *CONTAINS_KW();


    virtual std::any accept(antlr4::tree::ParseTreeVisitor *visitor) override;
   
  };

  JsonKeyContext* jsonKey();

  class  JsonValueContext : public antlr4::ParserRuleContext {
  public:
    JsonValueContext(antlr4::ParserRuleContext *parent, size_t invokingState);
    virtual size_t getRuleIndex() const override;
    antlr4::tree::TerminalNode *STRING();
    antlr4::tree::TerminalNode *DURATION_LIT();
    antlr4::tree::TerminalNode *PARAM_DURATION_LIT();
    antlr4::tree::TerminalNode *FLOAT();
    antlr4::tree::TerminalNode *INTEGER();
    antlr4::tree::TerminalNode *TRUE_KW();
    antlr4::tree::TerminalNode *FALSE_KW();
    antlr4::tree::TerminalNode *NULL_KW();
    antlr4::tree::TerminalNode *PARAM_REF();
    antlr4::tree::TerminalNode *RESOURCE_PATH();
    antlr4::tree::TerminalNode *IDENT();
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
    antlr4::tree::TerminalNode *DURATION_LIT();
    antlr4::tree::TerminalNode *PARAM_DURATION_LIT();
    antlr4::tree::TerminalNode *FLOAT();
    antlr4::tree::TerminalNode *INTEGER();
    antlr4::tree::TerminalNode *TRUE_KW();
    antlr4::tree::TerminalNode *FALSE_KW();
    antlr4::tree::TerminalNode *NULL_KW();
    antlr4::tree::TerminalNode *PARAM_REF();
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
