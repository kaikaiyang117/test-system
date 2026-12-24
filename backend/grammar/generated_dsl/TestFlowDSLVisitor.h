
// Generated from backend/grammar/TestFlowDSL.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"
#include "TestFlowDSLParser.h"


namespace thesis_dsl {

/**
 * This class defines an abstract visitor for a parse tree
 * produced by TestFlowDSLParser.
 */
class  TestFlowDSLVisitor : public antlr4::tree::AbstractParseTreeVisitor {
public:

  /**
   * Visit parse trees produced by TestFlowDSLParser.
   */
    virtual std::any visitScript(TestFlowDSLParser::ScriptContext *context) = 0;

    virtual std::any visitCaseHeader(TestFlowDSLParser::CaseHeaderContext *context) = 0;

    virtual std::any visitParamDecl(TestFlowDSLParser::ParamDeclContext *context) = 0;

    virtual std::any visitStageBlock(TestFlowDSLParser::StageBlockContext *context) = 0;

    virtual std::any visitStageName(TestFlowDSLParser::StageNameContext *context) = 0;

    virtual std::any visitStageElement(TestFlowDSLParser::StageElementContext *context) = 0;

    virtual std::any visitSampleDecl(TestFlowDSLParser::SampleDeclContext *context) = 0;

    virtual std::any visitTableSubscribeClause(TestFlowDSLParser::TableSubscribeClauseContext *context) = 0;

    virtual std::any visitTableSubscribeDecl(TestFlowDSLParser::TableSubscribeDeclContext *context) = 0;

    virtual std::any visitRebindDecl(TestFlowDSLParser::RebindDeclContext *context) = 0;

    virtual std::any visitEventWatcherDecl(TestFlowDSLParser::EventWatcherDeclContext *context) = 0;

    virtual std::any visitStageItem(TestFlowDSLParser::StageItemContext *context) = 0;

    virtual std::any visitTimeWindowClause(TestFlowDSLParser::TimeWindowClauseContext *context) = 0;

    virtual std::any visitStepModifier(TestFlowDSLParser::StepModifierContext *context) = 0;

    virtual std::any visitStepStmt(TestFlowDSLParser::StepStmtContext *context) = 0;

    virtual std::any visitLegacyBranchStmt(TestFlowDSLParser::LegacyBranchStmtContext *context) = 0;

    virtual std::any visitParallelBlock(TestFlowDSLParser::ParallelBlockContext *context) = 0;

    virtual std::any visitParallelItem(TestFlowDSLParser::ParallelItemContext *context) = 0;

    virtual std::any visitIfBlock(TestFlowDSLParser::IfBlockContext *context) = 0;

    virtual std::any visitElseClause(TestFlowDSLParser::ElseClauseContext *context) = 0;

    virtual std::any visitActionBody(TestFlowDSLParser::ActionBodyContext *context) = 0;

    virtual std::any visitCallAction(TestFlowDSLParser::CallActionContext *context) = 0;

    virtual std::any visitFaultAction(TestFlowDSLParser::FaultActionContext *context) = 0;

    virtual std::any visitWaitAction(TestFlowDSLParser::WaitActionContext *context) = 0;

    virtual std::any visitWaitUntilAction(TestFlowDSLParser::WaitUntilActionContext *context) = 0;

    virtual std::any visitDrmsAction(TestFlowDSLParser::DrmsActionContext *context) = 0;

    virtual std::any visitAssertAction(TestFlowDSLParser::AssertActionContext *context) = 0;

    virtual std::any visitAssertTiming(TestFlowDSLParser::AssertTimingContext *context) = 0;

    virtual std::any visitObserveClause(TestFlowDSLParser::ObserveClauseContext *context) = 0;

    virtual std::any visitCondOr(TestFlowDSLParser::CondOrContext *context) = 0;

    virtual std::any visitCondAnd(TestFlowDSLParser::CondAndContext *context) = 0;

    virtual std::any visitCondAtom(TestFlowDSLParser::CondAtomContext *context) = 0;

    virtual std::any visitCondParen(TestFlowDSLParser::CondParenContext *context) = 0;

    virtual std::any visitCondAbsDiff(TestFlowDSLParser::CondAbsDiffContext *context) = 0;

    virtual std::any visitCondCompare(TestFlowDSLParser::CondCompareContext *context) = 0;

    virtual std::any visitCompareOp(TestFlowDSLParser::CompareOpContext *context) = 0;

    virtual std::any visitNodeList(TestFlowDSLParser::NodeListContext *context) = 0;

    virtual std::any visitBracketTarget(TestFlowDSLParser::BracketTargetContext *context) = 0;

    virtual std::any visitNodeRef(TestFlowDSLParser::NodeRefContext *context) = 0;

    virtual std::any visitStepId(TestFlowDSLParser::StepIdContext *context) = 0;

    virtual std::any visitPathExpr(TestFlowDSLParser::PathExprContext *context) = 0;

    virtual std::any visitDurationVal(TestFlowDSLParser::DurationValContext *context) = 0;

    virtual std::any visitScalarNumber(TestFlowDSLParser::ScalarNumberContext *context) = 0;

    virtual std::any visitTextValue(TestFlowDSLParser::TextValueContext *context) = 0;

    virtual std::any visitJsonObject(TestFlowDSLParser::JsonObjectContext *context) = 0;

    virtual std::any visitJsonPair(TestFlowDSLParser::JsonPairContext *context) = 0;

    virtual std::any visitJsonKey(TestFlowDSLParser::JsonKeyContext *context) = 0;

    virtual std::any visitJsonValue(TestFlowDSLParser::JsonValueContext *context) = 0;

    virtual std::any visitJsonArray(TestFlowDSLParser::JsonArrayContext *context) = 0;

    virtual std::any visitLiteralValue(TestFlowDSLParser::LiteralValueContext *context) = 0;


};

}  // namespace thesis_dsl
