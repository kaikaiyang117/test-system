
// Generated from DRMSCLI.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"
#include "DRMSCLIVisitor.h"


/**
 * This class provides an empty implementation of DRMSCLIVisitor, which can be
 * extended to create a visitor which only needs to handle a subset of the available methods.
 */
class  DRMSCLIBaseVisitor : public DRMSCLIVisitor {
public:

  virtual std::any visitProgram(DRMSCLIParser::ProgramContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitStatement(DRMSCLIParser::StatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCreateStatement(DRMSCLIParser::CreateStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitAttributeCreateParams(DRMSCLIParser::AttributeCreateParamsContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitResourceObjectCreateParams(DRMSCLIParser::ResourceObjectCreateParamsContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitTableCreateParams(DRMSCLIParser::TableCreateParamsContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitRetrieveStatement(DRMSCLIParser::RetrieveStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitDiscoveryArg(DRMSCLIParser::DiscoveryArgContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitPaginationParams(DRMSCLIParser::PaginationParamsContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitPaginationArg(DRMSCLIParser::PaginationArgContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitServiceCallingStatement(DRMSCLIParser::ServiceCallingStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitUpdateStatement(DRMSCLIParser::UpdateStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCmdArgs(DRMSCLIParser::CmdArgsContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitLiteralValue(DRMSCLIParser::LiteralValueContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitDotName(DRMSCLIParser::DotNameContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitNamedValue(DRMSCLIParser::NamedValueContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitArrayLiteral(DRMSCLIParser::ArrayLiteralContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitJsonObject(DRMSCLIParser::JsonObjectContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitJsonPair(DRMSCLIParser::JsonPairContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitDeleteStatement(DRMSCLIParser::DeleteStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCreateSubscriptionStatement(DRMSCLIParser::CreateSubscriptionStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitStatusRef(DRMSCLIParser::StatusRefContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitSubscriptionParams(DRMSCLIParser::SubscriptionParamsContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitDeleteSubscriptionStatement(DRMSCLIParser::DeleteSubscriptionStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCreateDiscoveryStatement(DRMSCLIParser::CreateDiscoveryStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitDeleteDiscoveryStatement(DRMSCLIParser::DeleteDiscoveryStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitConditionStatement(DRMSCLIParser::ConditionStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCondition(DRMSCLIParser::ConditionContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitServiceStartStatement(DRMSCLIParser::ServiceStartStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitServiceStopStatement(DRMSCLIParser::ServiceStopStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitCreateResourceTreeStatement(DRMSCLIParser::CreateResourceTreeStatementContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitResourceId(DRMSCLIParser::ResourceIdContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitStringVal(DRMSCLIParser::StringValContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitBoolVal(DRMSCLIParser::BoolValContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitDataType(DRMSCLIParser::DataTypeContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitResourceTypeName(DRMSCLIParser::ResourceTypeNameContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitParamsPair(DRMSCLIParser::ParamsPairContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitKeyTypePair(DRMSCLIParser::KeyTypePairContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitValue(DRMSCLIParser::ValueContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitEventType(DRMSCLIParser::EventTypeContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitContentType(DRMSCLIParser::ContentTypeContext *ctx) override {
    return visitChildren(ctx);
  }

  virtual std::any visitServiceName(DRMSCLIParser::ServiceNameContext *ctx) override {
    return visitChildren(ctx);
  }


};

