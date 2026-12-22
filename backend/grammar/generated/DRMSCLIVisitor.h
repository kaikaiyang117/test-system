
// Generated from DRMSCLI.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"
#include "DRMSCLIParser.h"



/**
 * This class defines an abstract visitor for a parse tree
 * produced by DRMSCLIParser.
 */
class  DRMSCLIVisitor : public antlr4::tree::AbstractParseTreeVisitor {
public:

  /**
   * Visit parse trees produced by DRMSCLIParser.
   */
    virtual std::any visitProgram(DRMSCLIParser::ProgramContext *context) = 0;

    virtual std::any visitStatement(DRMSCLIParser::StatementContext *context) = 0;

    virtual std::any visitCreateStatement(DRMSCLIParser::CreateStatementContext *context) = 0;

    virtual std::any visitAttributeCreateParams(DRMSCLIParser::AttributeCreateParamsContext *context) = 0;

    virtual std::any visitResourceObjectCreateParams(DRMSCLIParser::ResourceObjectCreateParamsContext *context) = 0;

    virtual std::any visitTableCreateParams(DRMSCLIParser::TableCreateParamsContext *context) = 0;

    virtual std::any visitRetrieveStatement(DRMSCLIParser::RetrieveStatementContext *context) = 0;

    virtual std::any visitDiscoveryArg(DRMSCLIParser::DiscoveryArgContext *context) = 0;

    virtual std::any visitPaginationParams(DRMSCLIParser::PaginationParamsContext *context) = 0;

    virtual std::any visitPaginationArg(DRMSCLIParser::PaginationArgContext *context) = 0;

    virtual std::any visitServiceCallingStatement(DRMSCLIParser::ServiceCallingStatementContext *context) = 0;

    virtual std::any visitUpdateStatement(DRMSCLIParser::UpdateStatementContext *context) = 0;

    virtual std::any visitCmdArgs(DRMSCLIParser::CmdArgsContext *context) = 0;

    virtual std::any visitLiteralValue(DRMSCLIParser::LiteralValueContext *context) = 0;

    virtual std::any visitDotName(DRMSCLIParser::DotNameContext *context) = 0;

    virtual std::any visitNamedValue(DRMSCLIParser::NamedValueContext *context) = 0;

    virtual std::any visitArrayLiteral(DRMSCLIParser::ArrayLiteralContext *context) = 0;

    virtual std::any visitJsonObject(DRMSCLIParser::JsonObjectContext *context) = 0;

    virtual std::any visitJsonPair(DRMSCLIParser::JsonPairContext *context) = 0;

    virtual std::any visitDeleteStatement(DRMSCLIParser::DeleteStatementContext *context) = 0;

    virtual std::any visitCreateSubscriptionStatement(DRMSCLIParser::CreateSubscriptionStatementContext *context) = 0;

    virtual std::any visitStatusRef(DRMSCLIParser::StatusRefContext *context) = 0;

    virtual std::any visitSubscriptionParams(DRMSCLIParser::SubscriptionParamsContext *context) = 0;

    virtual std::any visitDeleteSubscriptionStatement(DRMSCLIParser::DeleteSubscriptionStatementContext *context) = 0;

    virtual std::any visitCreateDiscoveryStatement(DRMSCLIParser::CreateDiscoveryStatementContext *context) = 0;

    virtual std::any visitDeleteDiscoveryStatement(DRMSCLIParser::DeleteDiscoveryStatementContext *context) = 0;

    virtual std::any visitConditionStatement(DRMSCLIParser::ConditionStatementContext *context) = 0;

    virtual std::any visitCondition(DRMSCLIParser::ConditionContext *context) = 0;

    virtual std::any visitServiceStartStatement(DRMSCLIParser::ServiceStartStatementContext *context) = 0;

    virtual std::any visitServiceStopStatement(DRMSCLIParser::ServiceStopStatementContext *context) = 0;

    virtual std::any visitCreateResourceTreeStatement(DRMSCLIParser::CreateResourceTreeStatementContext *context) = 0;

    virtual std::any visitResourceId(DRMSCLIParser::ResourceIdContext *context) = 0;

    virtual std::any visitStringVal(DRMSCLIParser::StringValContext *context) = 0;

    virtual std::any visitBoolVal(DRMSCLIParser::BoolValContext *context) = 0;

    virtual std::any visitDataType(DRMSCLIParser::DataTypeContext *context) = 0;

    virtual std::any visitResourceTypeName(DRMSCLIParser::ResourceTypeNameContext *context) = 0;

    virtual std::any visitParamsPair(DRMSCLIParser::ParamsPairContext *context) = 0;

    virtual std::any visitKeyTypePair(DRMSCLIParser::KeyTypePairContext *context) = 0;

    virtual std::any visitValue(DRMSCLIParser::ValueContext *context) = 0;

    virtual std::any visitEventType(DRMSCLIParser::EventTypeContext *context) = 0;

    virtual std::any visitContentType(DRMSCLIParser::ContentTypeContext *context) = 0;

    virtual std::any visitServiceName(DRMSCLIParser::ServiceNameContext *context) = 0;


};

