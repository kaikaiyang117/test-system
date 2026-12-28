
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

    virtual std::any visitTopElement(TestFlowDSLParser::TopElementContext *context) = 0;

    virtual std::any visitRoleDecl(TestFlowDSLParser::RoleDeclContext *context) = 0;

    virtual std::any visitParamDecl(TestFlowDSLParser::ParamDeclContext *context) = 0;

    virtual std::any visitSetupBlock(TestFlowDSLParser::SetupBlockContext *context) = 0;

    virtual std::any visitPhaseBlock(TestFlowDSLParser::PhaseBlockContext *context) = 0;

    virtual std::any visitCleanupBlock(TestFlowDSLParser::CleanupBlockContext *context) = 0;

    virtual std::any visitPhaseClause(TestFlowDSLParser::PhaseClauseContext *context) = 0;

    virtual std::any visitPhaseElement(TestFlowDSLParser::PhaseElementContext *context) = 0;

    virtual std::any visitSubscribeDecl(TestFlowDSLParser::SubscribeDeclContext *context) = 0;

    virtual std::any visitSubscribeTargets(TestFlowDSLParser::SubscribeTargetsContext *context) = 0;

    virtual std::any visitSubClause(TestFlowDSLParser::SubClauseContext *context) = 0;

    virtual std::any visitWhenDecl(TestFlowDSLParser::WhenDeclContext *context) = 0;

    virtual std::any visitFlowStmt(TestFlowDSLParser::FlowStmtContext *context) = 0;

    virtual std::any visitRetrieveAssignStmt(TestFlowDSLParser::RetrieveAssignStmtContext *context) = 0;

    virtual std::any visitTaskBlock(TestFlowDSLParser::TaskBlockContext *context) = 0;

    virtual std::any visitTaskClause(TestFlowDSLParser::TaskClauseContext *context) = 0;

    virtual std::any visitNodeTarget(TestFlowDSLParser::NodeTargetContext *context) = 0;

    virtual std::any visitNodeRef(TestFlowDSLParser::NodeRefContext *context) = 0;

    virtual std::any visitLocalExecOp(TestFlowDSLParser::LocalExecOpContext *context) = 0;

    virtual std::any visitLocalWaitOp(TestFlowDSLParser::LocalWaitOpContext *context) = 0;

    virtual std::any visitWaitFixedStmt(TestFlowDSLParser::WaitFixedStmtContext *context) = 0;

    virtual std::any visitWaitCondStmt(TestFlowDSLParser::WaitCondStmtContext *context) = 0;

    virtual std::any visitAssertStmt(TestFlowDSLParser::AssertStmtContext *context) = 0;

    virtual std::any visitAssertClause(TestFlowDSLParser::AssertClauseContext *context) = 0;

    virtual std::any visitParallelBlock(TestFlowDSLParser::ParallelBlockContext *context) = 0;

    virtual std::any visitParallelClause(TestFlowDSLParser::ParallelClauseContext *context) = 0;

    virtual std::any visitIfBlock(TestFlowDSLParser::IfBlockContext *context) = 0;

    virtual std::any visitElseClause(TestFlowDSLParser::ElseClauseContext *context) = 0;

    virtual std::any visitOptionalBlock(TestFlowDSLParser::OptionalBlockContext *context) = 0;

    virtual std::any visitCondOr(TestFlowDSLParser::CondOrContext *context) = 0;

    virtual std::any visitCondAnd(TestFlowDSLParser::CondAndContext *context) = 0;

    virtual std::any visitCondAtom(TestFlowDSLParser::CondAtomContext *context) = 0;

    virtual std::any visitCondParen(TestFlowDSLParser::CondParenContext *context) = 0;

    virtual std::any visitCondAbsDiff(TestFlowDSLParser::CondAbsDiffContext *context) = 0;

    virtual std::any visitCondCompare(TestFlowDSLParser::CondCompareContext *context) = 0;

    virtual std::any visitExprOperand(TestFlowDSLParser::ExprOperandContext *context) = 0;

    virtual std::any visitCompareOp(TestFlowDSLParser::CompareOpContext *context) = 0;

    virtual std::any visitStepId(TestFlowDSLParser::StepIdContext *context) = 0;

    virtual std::any visitPathExpr(TestFlowDSLParser::PathExprContext *context) = 0;

    virtual std::any visitDurationVal(TestFlowDSLParser::DurationValContext *context) = 0;

    virtual std::any visitScalarNumber(TestFlowDSLParser::ScalarNumberContext *context) = 0;

    virtual std::any visitJsonObject(TestFlowDSLParser::JsonObjectContext *context) = 0;

    virtual std::any visitJsonPair(TestFlowDSLParser::JsonPairContext *context) = 0;

    virtual std::any visitJsonKey(TestFlowDSLParser::JsonKeyContext *context) = 0;

    virtual std::any visitJsonValue(TestFlowDSLParser::JsonValueContext *context) = 0;

    virtual std::any visitJsonArray(TestFlowDSLParser::JsonArrayContext *context) = 0;

    virtual std::any visitLiteralValue(TestFlowDSLParser::LiteralValueContext *context) = 0;


};

}  // namespace thesis_dsl
