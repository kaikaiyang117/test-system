
// Generated from backend/grammar/TestFlowDSL.g4 by ANTLR 4.10.1

#pragma once


#include "antlr4-runtime.h"


namespace thesis_dsl {


class  TestFlowDSLLexer : public antlr4::Lexer {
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

  explicit TestFlowDSLLexer(antlr4::CharStream *input);

  ~TestFlowDSLLexer() override;


  std::string getGrammarFileName() const override;

  const std::vector<std::string>& getRuleNames() const override;

  const std::vector<std::string>& getChannelNames() const override;

  const std::vector<std::string>& getModeNames() const override;

  const antlr4::dfa::Vocabulary& getVocabulary() const override;

  antlr4::atn::SerializedATNView getSerializedATN() const override;

  const antlr4::atn::ATN& getATN() const override;

  // By default the static state used to implement the lexer is lazily initialized during the first
  // call to the constructor. You can call this function if you wish to initialize the static state
  // ahead of time.
  static void initialize();

private:

  // Individual action functions triggered by action() above.

  // Individual semantic predicate functions triggered by sempred() above.

};

}  // namespace thesis_dsl
