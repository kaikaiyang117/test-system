
// Generated from backend/grammar/TestFlowDSL.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"
#include "TestFlowDSLVisitor.h"


namespace thesis_dsl {

/**
 * This class provides an empty implementation of TestFlowDSLVisitor, which can be
 * extended to create a visitor which only needs to handle a subset of the available methods.
 */
class  TestFlowDSLBaseVisitor : public TestFlowDSLVisitor {
public:

  virtual std::any visitScript(TestFlowDSLParser::ScriptContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCaseHeader(TestFlowDSLParser::CaseHeaderContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitTopElement(TestFlowDSLParser::TopElementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitRoleDecl(TestFlowDSLParser::RoleDeclContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitParamDecl(TestFlowDSLParser::ParamDeclContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitSetupBlock(TestFlowDSLParser::SetupBlockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitPhaseBlock(TestFlowDSLParser::PhaseBlockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCleanupBlock(TestFlowDSLParser::CleanupBlockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitPhaseClause(TestFlowDSLParser::PhaseClauseContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitPhaseElement(TestFlowDSLParser::PhaseElementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitSubscribeDecl(TestFlowDSLParser::SubscribeDeclContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitSubscribeTargets(TestFlowDSLParser::SubscribeTargetsContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitSubClause(TestFlowDSLParser::SubClauseContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitWhenDecl(TestFlowDSLParser::WhenDeclContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitFlowStmt(TestFlowDSLParser::FlowStmtContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitRetrieveAssignStmt(TestFlowDSLParser::RetrieveAssignStmtContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitTaskBlock(TestFlowDSLParser::TaskBlockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitTaskClause(TestFlowDSLParser::TaskClauseContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitNodeTarget(TestFlowDSLParser::NodeTargetContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitNodeRef(TestFlowDSLParser::NodeRefContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitLocalExecOp(TestFlowDSLParser::LocalExecOpContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitLocalWaitOp(TestFlowDSLParser::LocalWaitOpContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitWaitFixedStmt(TestFlowDSLParser::WaitFixedStmtContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitWaitCondStmt(TestFlowDSLParser::WaitCondStmtContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitAssertStmt(TestFlowDSLParser::AssertStmtContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitAssertClause(TestFlowDSLParser::AssertClauseContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitParallelBlock(TestFlowDSLParser::ParallelBlockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitParallelClause(TestFlowDSLParser::ParallelClauseContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitIfBlock(TestFlowDSLParser::IfBlockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitElseClause(TestFlowDSLParser::ElseClauseContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitOptionalBlock(TestFlowDSLParser::OptionalBlockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCondOr(TestFlowDSLParser::CondOrContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCondAnd(TestFlowDSLParser::CondAndContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCondAtom(TestFlowDSLParser::CondAtomContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCondParen(TestFlowDSLParser::CondParenContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCondAbsDiff(TestFlowDSLParser::CondAbsDiffContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCondCompare(TestFlowDSLParser::CondCompareContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitExprOperand(TestFlowDSLParser::ExprOperandContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCompareOp(TestFlowDSLParser::CompareOpContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitStepId(TestFlowDSLParser::StepIdContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitPathExpr(TestFlowDSLParser::PathExprContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitDurationVal(TestFlowDSLParser::DurationValContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitScalarNumber(TestFlowDSLParser::ScalarNumberContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitJsonObject(TestFlowDSLParser::JsonObjectContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitJsonPair(TestFlowDSLParser::JsonPairContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitJsonKey(TestFlowDSLParser::JsonKeyContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitJsonValue(TestFlowDSLParser::JsonValueContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitJsonArray(TestFlowDSLParser::JsonArrayContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitLiteralValue(TestFlowDSLParser::LiteralValueContext *ctx) override {
    return visitChildren(ctx);
  }


};

}  // namespace thesis_dsl
