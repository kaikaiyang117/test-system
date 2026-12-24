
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

  virtual std::any visitParamDecl(TestFlowDSLParser::ParamDeclContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitStageBlock(TestFlowDSLParser::StageBlockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitStageName(TestFlowDSLParser::StageNameContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitStageElement(TestFlowDSLParser::StageElementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitSampleDecl(TestFlowDSLParser::SampleDeclContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitTableSubscribeClause(TestFlowDSLParser::TableSubscribeClauseContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitTableSubscribeDecl(TestFlowDSLParser::TableSubscribeDeclContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitRebindDecl(TestFlowDSLParser::RebindDeclContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitEventWatcherDecl(TestFlowDSLParser::EventWatcherDeclContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitStageItem(TestFlowDSLParser::StageItemContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitTimeWindowClause(TestFlowDSLParser::TimeWindowClauseContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitStepModifier(TestFlowDSLParser::StepModifierContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitStepStmt(TestFlowDSLParser::StepStmtContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitLegacyBranchStmt(TestFlowDSLParser::LegacyBranchStmtContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitParallelBlock(TestFlowDSLParser::ParallelBlockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitParallelItem(TestFlowDSLParser::ParallelItemContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitIfBlock(TestFlowDSLParser::IfBlockContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitElseClause(TestFlowDSLParser::ElseClauseContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitActionBody(TestFlowDSLParser::ActionBodyContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCallAction(TestFlowDSLParser::CallActionContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitFaultAction(TestFlowDSLParser::FaultActionContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitWaitAction(TestFlowDSLParser::WaitActionContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitWaitUntilAction(TestFlowDSLParser::WaitUntilActionContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitDrmsAction(TestFlowDSLParser::DrmsActionContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitAssertAction(TestFlowDSLParser::AssertActionContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitAssertTiming(TestFlowDSLParser::AssertTimingContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitObserveClause(TestFlowDSLParser::ObserveClauseContext *ctx) override {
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

  virtual std::any visitCompareOp(TestFlowDSLParser::CompareOpContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitNodeList(TestFlowDSLParser::NodeListContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitBracketTarget(TestFlowDSLParser::BracketTargetContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitNodeRef(TestFlowDSLParser::NodeRefContext *ctx) override {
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

  virtual std::any visitTextValue(TestFlowDSLParser::TextValueContext *ctx) override {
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
