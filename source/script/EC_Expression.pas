unit EC_Expression;

interface

uses Classes, EC_Buf, SysUtils, Windows;

type
  ExceptionExpressionEC = class;
  TCodeAnalyzerEC = class;
  TCodeAnalyzerUnitEC = class;
  TCodeEC = class;
  TCodeProcessEC = class;
  TCodeUnitEC = class;
  TCompilerEC = class;
  TCompilerUnitEC = class;
  TExpressionEC = class;
  TExpressionInstrEC = class;
  TExpressionVarEC = class;
  TScriptDebugState = class;
  TVarArrayEC = class;
  TVarEC = class;
  PExpressionVarEC = ^TExpressionVarEC;
  PExpressionInstrEC = ^TExpressionInstrEC;
  PCodeAnalyzerUnitEC = ^TCodeAnalyzerUnitEC;
  PVarEC = ^TVarEC;
  PCodeExceptionHandler = ^TCodeExceptionHandler;
  ExceptionExpressionEC = class(Exception) // @size $0C
  end;
  TScriptStepCallback = procedure(StatementCount: Integer);

  TScriptValueKind = (value_empty = 0, value_int32 = 1, value_uint32 = 2, value_float64 = 3,
    value_string = 4, value_host_function = 5, value_library_function = 6, value_script_function = 7,
    value_class = 8, value_array = 9, value_reference = 10); // @size 0x1

  // DLL signature words use a separate numbering from TScriptValueKind.
  {$Z4}
  TLibraryValueKind = (library_void = 0, library_int32 = 1, library_uint32 = 2,
    library_float32 = 3, library_wide_cstring = 4, library_cell_pointer = 5, library_code_context = 6); // @size 0x4
  {$Z1}
  TCodeTokenKind = (token_newline = 0, token_open_paren = 1, token_close_paren = 2,
    token_open_brace = 3, token_close_brace = 4, token_open_bracket = 5, token_close_bracket = 6,
    token_block_comment_start = 7, token_block_comment_end = 8, token_line_comment = 9,
    token_dot = 10, token_arrow = 11, token_plus = 12, token_minus = 13,
    token_multiply = 14, token_divide = 15, token_modulo = 16, token_bit_and = 17,
    token_bit_or = 18, token_bit_xor = 19, token_bit_not = 20, token_logical_and = 21,
    token_logical_or = 22, token_logical_not = 23, token_shift_left = 24, token_shift_right = 25,
    token_assign = 26, token_equal = 27, token_not_equal = 28, token_less = 29,
    token_greater = 30, token_less_equal = 31, token_greater_equal = 32,
    token_semicolon = 33, token_colon = 34, token_comma = 35, token_whitespace = 36,
    token_string_literal = 37, token_unquoted_text = 38); // @size 0x1

  TCompilerTermKind = (term_int_literal = 0, term_uint_literal = 1,
    term_float_literal = 2, term_string_literal = 3, term_binary_operator = 4,
    term_unary_operator = 5, term_open_paren = 6, term_close_paren = 7,
    term_open_bracket = 8, term_close_bracket = 9, term_name_path = 10, term_function_call = 11,
    term_array_access = 12, term_value_slot = 13, term_comma = 14, term_assignment = 15); // @size 0x1

  TExpressionOpcode = (expr_op_negate = 0, expr_op_add = 1, expr_op_subtract = 2,
    expr_op_multiply = 3, expr_op_divide = 4, expr_op_modulo = 5, expr_op_bit_and = 6,
    expr_op_bit_or = 7, expr_op_bit_xor = 8, expr_op_bit_not = 9, expr_op_logical_and = 10, expr_op_logical_or = 11,
    expr_op_logical_not = 12, expr_op_shift_left = 13, expr_op_shift_right = 14, expr_op_less = 15,
    expr_op_greater = 16, expr_op_equal = 17, expr_op_not_equal = 18, expr_op_less_equal = 19,
    expr_op_greater_equal = 20, expr_op_assign = 21, expr_op_call_function = 22, expr_op_array_access = 23); // @size 0x1

  TExpressionVarKind = (expr_var_named_value = 0, expr_var_owned_value = 1, expr_var_array_element = 2); // @size 0x1

  TCodeOpcode = (code_label = 0, code_evaluate = 1, code_jump_if_false = 2,
    code_jump = 3, code_return = 4, code_push_handler = 5, code_pop_handler = 6,
    code_throw = 7); // @size 0x1
  TVarEC = class(TObject) // @size 0x38
  public
    Name: WideString; // @offset 0x04
    Kind: TScriptValueKind; // @offset 0x08
    IntValue: Integer; // @offset 0x0C
    DwordValue: Dword; // @offset 0x10
    StringValue: WideString; // @offset 0x14
    FloatValue: Double; // @offset 0x18
    ExternFunValue: Pointer; // @offset 0x20
    // Delphi dynamic array: TLibraryValueKind return kind, native address,
    // then TLibraryValueKind argument kinds. Address word is not an enum.
    LibraryFunData: array of Dword; // @offset 0x24
    FunctionValue: TCodeEC; // @offset 0x28
    ClassValue: TCodeEC; // @offset 0x2C
    ArrayValue: TVarArrayEC; // @offset 0x30
    RefValue: TVarEC; // @offset 0x34
    constructor Create(InitialKind: TScriptValueKind); // @addr 0x007A3434
    destructor Destroy; override; // @addr 0x007A348C
    procedure ConvertToKind(NewKind: TScriptValueKind); // @addr 0x007A34D0 @note "Preserves the value where conversion is supported; ResetKind discards it."
    procedure ResetKind(NewKind: TScriptValueKind); // @addr 0x007A3B68
    function RealVType: TScriptValueKind; // @addr 0x007A3BF4 @note "Returns value_reference for an unresolved reference."
    procedure AssignFrom(Source: TVarEC; CopyArrays: Boolean); // @addr 0x007A3C08
    function IsEmpty: Boolean; // @addr 0x007A3D50 @note "Tests this cell's tag without dereferencing."
    function GetInt: Integer; // @addr 0x007A3D58
    function GetDword: Dword; // @addr 0x007A3E00 @note "Reference cells delegate to GetInt, then reinterpret its bits."
    function GetFloat: Double; // @addr 0x007A3EA8
    function GetString: WideString; // @addr 0x007A3FC4 @note "Library cells return their import specification string."
    function GetExternFun: Pointer; // @addr 0x007A4110
    function GetFunction: TCodeEC; // @addr 0x007A41B4
    function GetClass: TCodeEC; // @addr 0x007A4258 @note "Reference cells delegate to GetFunction in the native code."
    function GetArray: TVarArrayEC; // @addr 0x007A42FC
    procedure SetInt(Value: Integer); // @addr 0x007A43A0
    procedure SetDword(Value: Dword); // @addr 0x007A44B8 @note "Reference cells delegate to SetInt with the same bits."
    procedure SetFloat(Value: Double); // @addr 0x007A45DC
    procedure SetString(const Value: WideString); // @addr 0x007A4710 @note "Assigns through references and converts to an existing destination kind; an empty cell becomes a string."
    procedure SetExternFun(Value: Pointer); // @addr 0x007A47F4
    procedure SetFunction(Value: TCodeEC); // @addr $7A48C0 @note "Native leaves empty and function cells unchanged; other kinds clear their payload or delegate through a reference."
    procedure SetClass(Value: TCodeEC); // @addr 0x007A497C @note "Value is borrowed; value_reference assignment uses the function-value setter."
    procedure SetArray(Value: TVarArrayEC); // @addr 0x007A4A48 @note "Value is borrowed; follows references."
    procedure SetRef(Value: TVarEC); // @addr 0x007A4B14
    function Resolve: TVarEC; // @addr 0x007A4BD4 @note "May return nil."
    procedure PackAnsiString; // @addr 0x007A4BE4 @note "Stores ANSI bytes inside StringValue's UTF-16 allocation."
    procedure UnpackAnsiString; // @addr 0x007A4C90 @note "Non-string cells are converted to string without unpacking."
    procedure CreateArray(Dimensions: array of Integer); // @addr 0x007A4F94 @note "Requires at least one dimension."
    procedure ResizeArray(Count: Integer; Dimension: Integer); // @addr $7A4FE8 @note "Nonpositive Count frees the array; positive Count resizes only when Dimension <= 0."
    procedure FreeArray; // @addr 0x007A503C @note "Frees nested arrays; retains value_array with a nil pointer."
    procedure OAdd(Left: TVarEC; Right: TVarEC); // @addr 0x007A506C
    procedure OSub(Left: TVarEC; Right: TVarEC); // @addr 0x007A5208
    procedure OMul(Left: TVarEC; Right: TVarEC); // @addr 0x007A53A4
    procedure ODiv(Left: TVarEC; Right: TVarEC); // @addr 0x007A5540
    procedure OMod(Left: TVarEC; Right: TVarEC); // @addr 0x007A56E8
    procedure OBitAnd(Left: TVarEC; Right: TVarEC); // @addr 0x007A5844
    procedure OBitOr(Left: TVarEC; Right: TVarEC); // @addr 0x007A59A0
    procedure OBitXor(Left: TVarEC; Right: TVarEC); // @addr 0x007A5AFC
    procedure OAnd(Left: TVarEC; Right: TVarEC); // @addr 0x007A5C58
    procedure OOr(Left: TVarEC; Right: TVarEC); // @addr 0x007A5DD0
    procedure OShl(Left: TVarEC; Right: TVarEC); // @addr 0x007A5F44
    procedure OShr(Left: TVarEC; Right: TVarEC); // @addr 0x007A609C
    procedure OEqual(Left: TVarEC; Right: TVarEC); // @addr 0x007A61F4
    procedure ONotEqual(Left: TVarEC; Right: TVarEC); // @addr 0x007A63DC
    procedure OLess(Left: TVarEC; Right: TVarEC); // @addr 0x007A65C8
    procedure OMore(Left: TVarEC; Right: TVarEC); // @addr 0x007A67B0
    procedure OLessEqual(Left: TVarEC; Right: TVarEC); // @addr 0x007A6998
    procedure OMoreEqual(Left: TVarEC; Right: TVarEC); // @addr 0x007A6B84
    procedure OMinus(Value: TVarEC); // @addr 0x007A6D70
    procedure OBitNot(Value: TVarEC); // @addr 0x007A6ECC
    procedure ONot(Value: TVarEC); // @addr 0x007A6FD4
    procedure Assume(Source: TVarEC; CopyArrays: Boolean); // @addr 0x007A710C @note "Assigns through references, converting to the destination kind."
    function EqualsValue(Other: TVarEC): Boolean; // @addr 0x007A73D4
    function LessThan(Other: TVarEC): Boolean; // @addr 0x007A754C
    function GreaterThan(Other: TVarEC): Boolean; // @addr 0x007A76AC
    function IsTrue: Boolean; // @addr 0x007A780C
    procedure SaveToBuffer(Buffer: TBufEC); // @addr 0x007A793C @note "Only scalar, string and array kinds have serialized payloads."
    procedure LoadFromBuffer(Buffer: TBufEC); // @addr 0x007A79C8
    procedure SetLibrarySignature(Signature: array of Dword); // @addr 0x007B1314 @note "Does not change Kind."
    // Converted views follow references and retain the existing cell-kind rules.
    property AsInteger: Integer read GetInt write SetInt;
    property AsDword: Dword read GetDword write SetDword;
    property AsFloat: Double read GetFloat write SetFloat;
    property AsString: WideString read GetString write SetString;
    property AsExternFun: Pointer read GetExternFun write SetExternFun;
    property AsFunction: TCodeEC read GetFunction write SetFunction;
    property AsClass: TCodeEC read GetClass write SetClass;
    property AsArray: TVarArrayEC read GetArray write SetArray;
    property ValueKind: TScriptValueKind read RealVType;
  end;

  TVarArrayEC = class(TObject) // @size 0x10
  public
    Count: Integer; // @offset 0x04
    Data: PVarEC; // @offset 0x08
    NameOrder: PInteger; // @offset 0x0C
    constructor Create; // @addr 0x007A7AB8
    destructor Destroy; override; // @addr 0x007A7AF0

    procedure ClearStorage; // @addr 0x007A7B1C @note "Does not free cells; use Clear for owned entries."
    procedure Clear; // @addr 0x007A7B60
    procedure CopyFrom(Source: TVarArrayEC; CopyArrays: Boolean); // @addr 0x007A7BC4
    function FindNameOrderIndex(const Name: WideString): Integer; // @addr 0x007A7C90 @note "Returns -1 when absent."
    function FindNameInsertionIndex(const Name: WideString): Integer; // @addr 0x007A7D24
    procedure SetNameOrderIndex(Index: Integer; DataIndex: Integer); // @addr 0x007A7DBC @note "Does not validate either index."
    function GetNameOrderIndex(Index: Integer): Integer; // @addr 0x007A7DD0
    function GetItemByNameOrder(Index: Integer): TVarEC; // @addr 0x007A7DE0
    function FindNameOrderForDataIndex(DataIndex: Integer): Integer; // @addr 0x007A7DF8
    function GetItem(Index: Integer): TVarEC; // @addr 0x007A7E2C
    procedure SetItem(Index: Integer; Value: TVarEC); // @addr 0x007A7E3C @note "Does not validate Index, free the old cell, or update NameOrder."
    function GetItemNE(Index: Integer): TVarEC; // @addr 0x007A7E50 @note "Returns nil for an out-of-range index."
    function IndexOf(Value: TVarEC): Integer; // @addr 0x007A7E64
    function GetVar(const Name: WideString): TVarEC; // @addr 0x007A7E98
    function GetVarNE(const Name: WideString): TVarEC; // @addr 0x007A7F40 @note "Returns nil when absent."
    procedure Delete(Index: Integer); // @addr 0x007A7FE4 @note "Frees the cell; ignores invalid indexes."
    procedure Remove(Value: TVarEC); // @addr 0x007A80A4
    procedure DeleteByName(const Name: WideString); // @addr 0x007A80C0
    procedure AddItem(Value: TVarEC); // @addr 0x007A817C @note "Takes ownership of Value."
    function Add(const Name: WideString; Kind: TScriptValueKind): TVarEC; // @addr 0x007A8288
    procedure SaveToBuffer(Buffer: TBufEC); // @addr 0x007A82F4
    procedure LoadFromBuffer(Buffer: TBufEC); // @addr 0x007A832C @note "Clears existing cells before reading."
    procedure AppendFromBuffer(Buffer: TBufEC); // @addr 0x007A8374

    property Items[Index: Integer]: TVarEC read GetItem write SetItem; default;
    // NamedItems creates a missing cell; GetVarNE remains an explicit lookup.
    property NamedItems[const Name: WideString]: TVarEC read GetVar;
  end;

  TCodeAnalyzerUnitEC = class(TObject) // @size 0x1C
  public
    Prev: TCodeAnalyzerUnitEC; // @offset 0x04
    Next: TCodeAnalyzerUnitEC; // @offset 0x08
    TokenKind: TCodeTokenKind; // @offset 0x0C
    SourceStart: Integer; // @offset 0x10
    SourceLength: Integer; // @offset 0x14
    Text: WideString; // @offset 0x18
  end;

  TCodeAnalyzerEC = class(TObject) // @size 0x14
  public
    FirstFree: TCodeAnalyzerUnitEC; // @offset 0x04
    LastFree: TCodeAnalyzerUnitEC; // @offset 0x08
    First: TCodeAnalyzerUnitEC; // @offset 0x0C
    Last: TCodeAnalyzerUnitEC; // @offset 0x10
    constructor Create; // @addr 0x007A83B8
    destructor Destroy; override; // @addr 0x007A83F0
    procedure Clear; // @addr 0x007A841C @note "Also frees pooled nodes."
    procedure ReserveTokens(Count: Integer); // @addr 0x007A8468
    function AcquireToken: TCodeAnalyzerUnitEC; // @addr 0x007A84A8
    procedure RecycleToken(Token: TCodeAnalyzerUnitEC); // @addr 0x007A84F4
    procedure ClearTokens; // @addr 0x007A8518 @note "Retains token storage for reuse."
    function AddToken: TCodeAnalyzerUnitEC; // @addr 0x007A8530
    procedure DeleteToken(Token: TCodeAnalyzerUnitEC); // @addr 0x007A8560
    procedure AppendText(Text: WideString; SourceOffset: Integer; NewlineOffset: Integer); // @addr 0x007A8598 @note "NewlineOffset is added to the source-position base at each newline."
    procedure Tokenize(Text: WideString; NewlineOffset: Integer = 0); // @addr 0x007A9CD4 @note "Replaces existing tokens; source offsets start at zero."
    function ValidateDelimiters: WideString; // @addr 0x007A9D58 @note "Returns an empty string on success."
    procedure RemoveWhitespace; // @addr 0x007AA018
    procedure RemoveNewlines; // @addr 0x007AA040
    procedure RemoveComments; // @addr 0x007AA068 @note "Supports nested block comments."
  end;

  TScriptIncludeResolver = function(SourceContext: Pointer; const Name: WideString;
    InsertSource: Boolean; var IncludedContext: Pointer; Analyzer: TCodeAnalyzerEC): Integer;
  TExpressionCallback = procedure(av: array of TVarEC; Code: TCodeEC);
  TExpressionInstrEC = class(TObject) // @size 0x10
  public
    Opcode: TExpressionOpcode; // @offset 0x04
    OperandCount: Integer; // @offset 0x08
    // Indices into TExpressionEC.Variables: destination first, then sources.
    // expr_op_call_function uses destination, callee, arguments; expr_op_array_access uses destination, array, indices.
    Operands: array of Integer; // @offset 0x0C
    destructor Destroy; override; // @addr 0x007AA0F0
    procedure CopyFrom(Source: TExpressionInstrEC); // @addr 0x007AA248
  end;

  TExpressionVarEC = class(TObject) // @size 0x14
  public
    Kind: TExpressionVarKind; // @offset 0x04
    Name: WideString; // @offset 0x08
    MemberPath: array of WideString; // @offset 0x0C
    Value: TVarEC; // @offset 0x10
    destructor Destroy; override; // @addr 0x007AA2AC
    procedure CopyFrom(Source: TExpressionVarEC); // @addr 0x007AA2F4
    function SplitMemberPath: Boolean; // @addr 0x007AA398 @note "Replaces Name with its root component. Always returns true."
    function GetFullName: WideString; // @addr 0x007AA4BC
    function Resolve(InitialKind: TScriptValueKind): TVarEC; // @addr 0x007AA510 @note "Only expr_var_owned_value slots allocate values."
  end;

  TExpressionEC = class(TObject) // @size 0x1C
  public
    VariableCount: Integer; // @offset 0x04
    Variables: PExpressionVarEC; // @offset 0x08
    InstructionCount: Integer; // @offset 0x0C
    Instructions: PExpressionInstrEC; // @offset 0x10
    SharedInstructions: Boolean; // @offset 0x14
    ResultIndex: Integer; // @offset 0x18
    constructor Create; // @addr 0x007AA6FC
    destructor Destroy; override; // @addr 0x007AA734
    procedure Clear; // @addr 0x007AA760
    procedure CopyFrom(Source: TExpressionEC); // @addr 0x007AA7A0
    procedure CopyFromFast(Source: TExpressionEC); // @addr 0x007AA81C @note "Borrows Source's instruction array."
    function AddVariable: Integer; // @addr 0x007AA878 @note "Returns a zero-based index; the new slot starts with zero-initialized expr_var_named_value kind."
    procedure DeleteVariable(Index: Integer); // @addr 0x007AA8DC
    function GetVariable(Index: Integer): TExpressionVarEC; cdecl; // @addr 0x007AA948 @ida "TExpressionVarEC *__cdecl $name(TExpressionEC *Self, int Index);"
    procedure SetVariable(Index: Integer; Value: TExpressionVarEC); cdecl; // @addr 0x007AA960 @ida "void __cdecl $name(TExpressionEC *Self, int Index, TExpressionVarEC *Value);"
    function AddInstruction: Integer; // @addr 0x007AA97C
    procedure DeleteInstruction(Index: Integer); // @addr 0x007AA9E0
    function GetInstruction(Index: Integer): TExpressionInstrEC; cdecl; // @addr 0x007AAA4C @ida "TExpressionInstrEC *__cdecl $name(TExpressionEC *Self, int Index);"
    procedure SetInstruction(Index: Integer; Value: TExpressionInstrEC); cdecl; // @addr 0x007AAA64 @ida "void __cdecl $name(TExpressionEC *Self, int Index, TExpressionInstrEC *Value);"
    function Compile(Analyzer: TCodeAnalyzerEC; FirstToken: TCodeAnalyzerUnitEC; EndToken: TCodeAnalyzerUnitEC; NextToken: PCodeAnalyzerUnitEC): WideString; // @addr 0x007AAA80 @note "EndToken is exclusive; nil FirstToken starts at Analyzer.First. NextToken may be nil. Clears the previous expression before compiling."
    procedure Link(Scope: TVarArrayEC; OnlyUnlinked: Boolean); // @addr 0x007ABB58
    procedure Evaluate(Process: TCodeProcessEC; Code: TCodeEC; DebugContext: TScriptDebugState); // @addr 0x007ABBD8
    function GetResult: TVarEC; // @addr 0x007ACE60
  end;

  TCodeUnitEC = class(TObject) // @size 0x2C
  public
    Prev: TCodeUnitEC; // @offset 0x04
    Next: TCodeUnitEC; // @offset 0x08
    Opcode: TCodeOpcode; // @offset 0x0C
    Expression: TExpressionEC; // @offset 0x10
    Target: TCodeUnitEC; // @offset 0x14
    ExceptionVar: TVarEC; // @offset 0x18
    SourceStart: Integer; // @offset 0x1C
    SourceLength: Integer; // @offset 0x20
    SourceContext: Pointer; // @offset 0x24  Compiler-supplied source/debug identity.
    Breakpoint: Boolean; // @offset 0x28

    destructor Destroy; override; // @addr 0x007AD248
  end;

  TCodeProcessEC = class(TObject) // @size 0x0C
  public
    Handlers: TList; // @offset 0x04
    Exceptions: TList; // @offset 0x08
    constructor Create; // @addr 0x007AD280
    destructor Destroy; override; // @addr 0x007AD2D4
    procedure Clear; // @addr 0x007AD31C
    procedure PushHandler(Code: TCodeEC; Handler: TCodeUnitEC); // @addr 0x007AD3A0
    procedure PopHandler; // @addr 0x007AD3CC
    function GetHandler: PCodeExceptionHandler; // @addr 0x007AD408
    procedure PushException(Value: TVarEC); // @addr 0x007AD420
    procedure PopException; // @addr 0x007AD46C @note "Does not free the exception value; the caller assumes ownership."
    function GetException: PVarEC; // @addr 0x007AD4A8
    procedure RaiseUnhandledExceptions; // @addr $7AD4C0
  end;

  TCodeEC = class(TObject) // @size 0x28
  public
    Parent: TCodeEC; // @offset 0x04
    IsClassDefinition: Boolean; // @offset 0x08
    Name: WideString; // @offset 0x0C
    First: TCodeUnitEC; // @offset 0x10
    Last: TCodeUnitEC; // @offset 0x14
    LocalVar: TVarArrayEC; // @offset 0x18
    Process: TCodeProcessEC; // @offset 0x1C
    DebugContext: TScriptDebugState; // @offset 0x20
    ScriptFunLinked: Boolean; // @offset 0x24
    constructor Create; // @addr 0x007AD5C4
    destructor Destroy; override; // @addr 0x007AD60C
    procedure Clear; // @addr 0x007AD640
    procedure CopyFrom(Source: TCodeEC); // @addr 0x007AD664
    procedure CopyFromFast(Source: TCodeEC); // @addr 0x007AD758 @note "Expression instructions remain shared with Source."
    function FindVar(Name: WideString): TVarEC; // @addr 0x007AD858
    procedure DeleteCodeUnit(CodeUnit: TCodeUnitEC); // @addr 0x007AD8F8
    function AddCodeUnit: TCodeUnitEC; // @addr 0x007AD934
    function InsertCodeUnitBefore(BeforeUnit: TCodeUnitEC): TCodeUnitEC; // @addr 0x007AD968 @note "Inserts before BeforeUnit; nil appends."
    function Compile(Analyzer: TCodeAnalyzerEC; SourceContext: Pointer; IncludeResolver: TScriptIncludeResolver; FirstToken: TCodeAnalyzerUnitEC; NextToken: PCodeAnalyzerUnitEC): WideString; // @addr 0x007AD9AC @note "NextToken may be nil."
    function CompileBlock(Analyzer: TCodeAnalyzerEC; SourceContext: Pointer; IncludeResolver: TScriptIncludeResolver; Token: TCodeAnalyzerUnitEC; BeforeUnit: TCodeUnitEC; NextToken: PCodeAnalyzerUnitEC; StatementEnd: PCodeAnalyzerUnitEC; BreakTarget: TCodeUnitEC; ContinueTarget: TCodeUnitEC): WideString; // @addr $7ADE58
    procedure LinkAll(Scope: TVarArrayEC; OnlyUnlinked: Boolean); // @addr 0x007AFD64
    procedure LinkLocalScopes; // @addr 0x007AFE0C
    procedure Run(Process: TCodeProcessEC); // @addr 0x007AFE68
    procedure RunDebug(Process: TCodeProcessEC; DebugContext: TScriptDebugState); // @addr 0x007B00BC
  end;

  TCodeExceptionHandler = packed record // @size 0x08
    Code: TCodeEC; // @offset 0x00
    Handler: TCodeUnitEC; // @offset 0x04
  end;

  TCompilerUnitEC = class(TObject) // @size 0x30
  public
    Prev: TCompilerUnitEC; // @offset 0x04
    Next: TCompilerUnitEC; // @offset 0x08
    Kind: TCompilerTermKind; // @offset 0x0C
    OperatorToken: TCodeTokenKind; // @offset 0x0D
    Text: WideString; // @offset 0x10
    VariableIndex: Integer; // @offset 0x14
    IntValue: Integer; // @offset 0x18
    DwordValue: Dword; // @offset 0x1C
    FloatValue: Double; // @offset 0x20
    SourceStart: Integer; // @offset 0x28
    SourceLength: Integer; // @offset 0x2C
  end;

  TCompilerEC = class(TObject) // @size 0x0C
  public
    First: TCompilerUnitEC; // @offset 0x04
    Last: TCompilerUnitEC; // @offset 0x08
    constructor Create; // @addr 0x007ACEC0
    destructor Destroy; override; // @addr 0x007ACEF8
    procedure Clear; // @addr 0x007ACF24
    function AddUnit: TCompilerUnitEC; // @addr 0x007ACF3C
    procedure DeleteUnit(UnitNode: TCompilerUnitEC); // @addr 0x007ACF70
    function FindReducibleOperator: TCompilerUnitEC; // @addr 0x007ACFAC @note "Returns nil when no operator qualifies."
    function FindReducibleIndex: TCompilerUnitEC; // @addr 0x007AD1C0
    function FindReducibleCall: TCompilerUnitEC; // @addr 0x007AD204
  end;

  // Class declaration inferred from the first field at +4; no retained VMT is known.
  TScriptDebugState = class(TObject) // @partial
  public
    Paused: Boolean; // @offset $04
    StopEvent: Dword; // @offset $08
    ResumeEvent: Dword; // @offset $0C
    StepMode: Byte; // @offset $10
    CurrentUnit: TCodeUnitEC; // @offset $14
    CurrentCode: TCodeEC; // @offset $18
  end;

var
  ScriptCallTrace: array[0..19] of TVarEC; // @addr $81CE78
  ScriptCallTracePosition: Integer = 0; // @addr $812ED4
  ScriptCallTraceCount: Integer = 0; // @addr $812ED8

const
  ScriptHexDigits: array[0..15] of WideChar = ('0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'); // @addr $812EDC

var
  ScriptStepInterval: Integer = 0; // @addr $812EFC
  ScriptStepCallback: TScriptStepCallback = nil; // @addr $812F00
function CompareScriptNames(Left: PWideChar; Right: PWideChar): Integer; cdecl; // @addr 0x007A29C4 @note "Case-sensitive ordinal comparison; accepts nil and returns -1, 0 or 1."
function TrimScriptString(Text: WideString): WideString; // @addr 0x007A2A1C
function ScriptStringToInt(Text: WideString): Integer; // @addr 0x007A2B00 @note "Collects decimal digits while ignoring other characters; negative only for a leading minus."
function ScriptFloatToString(Value: Double): WideString; // @addr 0x007A2BA8 @ida "void __userpurge $name(unsigned __int16 **Result@<eax>, double Value@<^0>);" @note "Uses a dot decimal separator."
function ScriptDwordToHex(Value: Dword): WideString; // @addr 0x007A2C18
function ScriptStringToFloat(Text: WideString): Double; // @addr 0x007A2CB8 @note "Ignores nonnumeric characters; not a strict literal validator."
function IsScriptIntegerText(Text: WideString): Boolean; // @addr 0x007A2DDC @note "Also accepts empty text and a lone minus."
function IsNonIntegerScriptText(Text: WideString): Boolean; // @addr 0x007A2E5C
function FormatScriptError(Code: Integer; Position: Integer): WideString; // @addr $7A2EAC @note "Encodes error code and source position as a comma-separated decimal pair."
function TryReadFloatLiteral(var Token: TCodeAnalyzerUnitEC; out Value: Double): Boolean; // @addr 0x007A2F38 @note "Requires a decimal point and fractional digits; supports an exponent suffix. Token advances only on success; Value may change on failure."
function TryReadIntegerLiteral(var Token: TCodeAnalyzerUnitEC; out Value: Integer): Boolean; // @addr 0x007A31F8
function TryReadStringLiteral(var Token: TCodeAnalyzerUnitEC; var Value: WideString): Boolean; // @addr 0x007A3258
function TryReadDwordLiteral(var Token: TCodeAnalyzerUnitEC; out Value: Dword): Boolean; // @addr 0x007A3284 @note "Reads h/H hexadecimal and b/B binary suffixes. Token advances only on success; Value may change on failure."
function TryReadMemberName(var Token: TCodeAnalyzerUnitEC; var Name: WideString): Boolean; // @addr 0x007A33A0 @note "Requires a nonnil initial Token."
procedure FreeScriptArrayTree(Values: TVarArrayEC); // @addr 0x007A4D04 @note "Requires an acyclic ownership tree."
procedure GrowScriptArray(Values: TVarArrayEC; Dimensions: array of Integer; DimensionIndex: Integer); // @addr 0x007A4D58 @note "Does not shrink or resize existing children."
procedure ResizeScriptArray(Values: TVarArrayEC; Count: Integer); // @addr 0x007A4E9C @note "Only the outer dimension changes; new children inherit the first child's dimensions."
procedure InitInstr(Instruction: TExpressionInstrEC; Token: TCodeTokenKind); // @addr 0x007AA124 @note "Sets Opcode only. Accepts arithmetic, logical and comparison tokens; other tokens raise."
procedure SetScriptStepCallback(Callback: TScriptStepCallback; Interval: Integer); // @addr 0x007AFE5C @note "Callback is a Delphi register procedure taking the cumulative statement count."
// Native expression callbacks: av[0] is the script result; code is the caller.
procedure EF_Min(av: array of TVarEC; code: TCodeEC); // @addr 0x007B03A0
procedure EF_Max(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0458
procedure EF_NewArray(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0538
procedure EF_ArrayChange(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0634
procedure EF_Free(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0680
procedure EF_Count(av: array of TVarEC; code: TCodeEC); // @addr 0x007B06D0
procedure EF_Copy(av: array of TVarEC; code: TCodeEC); // @addr 0x007B076C
procedure EF_Abs(av: array of TVarEC; code: TCodeEC); // @addr 0x007B07BC
procedure EF_ArcTan(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0820
procedure EF_Exp(av: array of TVarEC; code: TCodeEC); // @addr 0x007B086C
procedure EF_Ln(av: array of TVarEC; code: TCodeEC); // @addr 0x007B08B8
procedure EF_Round(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0904
procedure EF_Sin(av: array of TVarEC; code: TCodeEC); // @addr 0x007B09A0
procedure EF_Cos(av: array of TVarEC; code: TCodeEC); // @addr 0x007B09EC
procedure EF_Sqr(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0A38
procedure EF_Sqrt(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0AA8
procedure EF_Frac(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0AF4
procedure EF_Int(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0B40
procedure EF_Ord(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0B80
procedure EF_Rnd(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0BF8
procedure EF_Randomize(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0C38
procedure EF_RandSeed(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0C5C
procedure EF_SubStr(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0CA8
procedure EF_FindSubStr(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0D8C
procedure EF_Trim(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0EA8
procedure EF_ToAnsi(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0F24
procedure EF_ToUnicode(av: array of TVarEC; code: TCodeEC); // @addr 0x007B0F98
procedure EF_LowerCase(av: array of TVarEC; code: TCodeEC); // @addr 0x007B100C
procedure EF_UpperCase(av: array of TVarEC; code: TCodeEC); // @addr 0x007B1138
procedure EF_LoadLibrary(av: array of TVarEC; code: TCodeEC); // @addr 0x007B1264
procedure EF_FreeLibrary(av: array of TVarEC; code: TCodeEC); // @addr 0x007B12D8
procedure EF_LibraryFunction(av: array of TVarEC; code: TCodeEC); // @addr 0x007B1374 @note "av[1..3] are the module handle, return-kind name and export name; later arguments name parameter kinds."
procedure EF_New(av: array of TVarEC; code: TCodeEC); // @addr 0x007B1684 @note "Looks up class definitions in the root scope; the instance shares their expression instructions."
procedure EF_Delete(av: array of TVarEC; code: TCodeEC); // @addr 0x007B1748 @note "Also resets av[1]."
procedure RegisterExpressionBuiltins(Scope: TVarArrayEC); // @addr 0x007B1790

{$IFDEF DECOMP_METADATA}
type
  TLibrarySignature = array of Dword;
{$ENDIF}

implementation

uses Math;

{ @routine $7A29C4 CompareScriptNames }
function CompareScriptNames(Left, Right: PWideChar): Integer; cdecl;
asm
  PUSH ESI
  PUSH EDI
  PUSH EBX
  PUSH EDX
  MOV ESI, Left
  MOV EDI, Right
  TEST ESI, ESI
  JNZ @@LeftPresent
  MOV EAX, -1
  TEST EDI, EDI
  JNZ @@Done
  XOR EAX, EAX
  JMP @@Done
@@LeftPresent:
  TEST EDI, EDI
  JNZ @@Compare
  MOV EAX, 1
  JMP @@Done
@@Compare:
  MOV BX, [ESI]
  MOV DX, [EDI]
  ADD ESI, 2
  ADD EDI, 2
  CMP BX, DX
  JNZ @@Different
  XOR EAX, EAX
  TEST DX, DX
  JNZ @@Compare
  JMP @@Done
@@Different:
  MOV EAX, 1
  JA @@Done
  MOV EAX, -1
@@Done:
  POP EDX
  POP EBX
  POP EDI
  POP ESI
end;
{ @end $7A29C4 }

{ @routine $7A2A1C TrimScriptString }
function TrimScriptString(Text: WideString): WideString;
var
  C, Count, First, Last: Integer;
begin
  Count := Length(Text);
  First := 0;
  while First < Count do
  begin
    C := Ord(Text[First + 1]);
    if (C = Ord(' ')) or (C = 9) or (C = 13) or (C = 10) or (C = 0) then Inc(First)
    else Break;
  end;
  if First >= Count then
  begin
    Result := '';
    Exit;
  end;
  Last := Count - 1;
  while Last >= 0 do
  begin
    C := Ord(Text[Last + 1]);
    if (C = Ord(' ')) or (C = 9) or (C = 13) or (C = 10) or (C = 0) then Dec(Last)
    else Break;
  end;
  if Last < First then
  begin
    Result := '';
    Exit;
  end;
  SetLength(Result, Last - First + 1);
  Result := Copy(Text, First + 1, Last - First + 1);
end;
{ @end $7A2A1C }

{ @routine $7A2B00 ScriptStringToInt }
function ScriptStringToInt(Text: WideString): Integer;
var
  Count, i, Sign: Integer;
begin
  Result := 0;
  Count := Length(Text);
  Sign := 1;
  for i := 1 to Count do
    if (Integer(Text[i]) >= Ord('0')) and (Integer(Text[i]) <= Ord('9')) then Result := Result * 10 + (Ord(Text[i]) - Ord('0'))
    else if (Text[i] = '-') and (i = 1) then Sign := Sign * -1;
  Result := Sign * Result;
end;
{ @end $7A2B00 }

{ @routine $7A2BA8 ScriptFloatToString }
function ScriptFloatToString(Value: Double): WideString;
var
  SavedSeparator: AnsiChar;
begin
  SavedSeparator := DecimalSeparator;
  DecimalSeparator := '.';
  Result := FloatToStr(Value);
  DecimalSeparator := SavedSeparator;
end;
{ @end $7A2BA8 }

{ @routine $7A2C18 ScriptDwordToHex }
function ScriptDwordToHex(Value: Dword): WideString;
begin
  Result := '';
  while Value <> 0 do
  begin
    Result := ScriptHexDigits[Value - (Value shr 4) shl 4] + Result;
    Value := Value div 16;
  end;
  if Result = '' then Result := '0';
end;
{ @end $7A2C18 }

{ @routine $7A2CB8 ScriptStringToFloat }
function ScriptStringToFloat(Text: WideString): Double;
var
  i, Count: Integer;
  Value, Divisor: Double;
  C: Integer;
begin
  Count := Length(Text);
  if Count < 1 then
  begin
    Result := 0;
    Exit;
  end;
  Value := 0;
  for i := 0 to Count - 1 do
  begin
    C := Ord(Text[i + 1]);
    if (C >= Ord('0')) and (C <= Ord('9')) then Value := Value * 10 + (C - Ord('0'))
    else if C = Ord('.') then Break;
  end;
  Inc(i);
  Divisor := 10;
  while i < Count do
  begin
    C := Ord(Text[i + 1]);
    if (C >= Ord('0')) and (C <= Ord('9')) then
    begin
      Value := (C - Ord('0')) / Divisor + Value;
      Divisor := Divisor * 10;
    end;
    Inc(i);
  end;
  for i := 0 to Count - 1 do
    if Integer(Text[i + 1]) = Ord('-') then
    begin
      Value := -Value;
      Break;
    end;
  Result := Value;
end;
{ @end $7A2CB8 }

{ @routine $7A2DDC IsScriptIntegerText }
function IsScriptIntegerText(Text: WideString): Boolean;
var
  i, Count: Integer;
begin
  Count := Length(Text);
  for i := 0 to Count - 1 do
    if ((Text[i + 1] < '0') or (Text[i + 1] > '9')) and
      ((Text[i + 1] <> '-') or (i > 0)) then
    begin
      Result := False;
      Exit;
    end;
  Result := True;
end;
{ @end $7A2DDC }

{ @routine $7A2E5C IsNonIntegerScriptText }
function IsNonIntegerScriptText(Text: WideString): Boolean;
begin
  Result := not IsScriptIntegerText(Text);
end;
{ @end $7A2E5C }

{ @routine $7A2EAC FormatScriptError }
function FormatScriptError(Code, Position: Integer): WideString;
begin
  Result := IntToStr(Code) + ',' + IntToStr(Position);
end;
{ @end $7A2EAC }

{ @routine $7A2F38 TryReadFloatLiteral }
function TryReadFloatLiteral(var Token: TCodeAnalyzerUnitEC; out Value: Double): Boolean;
var
  Sign, Fraction, Exponent: Double;
  Current: TCodeAnalyzerUnitEC;
  C: WideChar;
  i, Count: Integer;
  ExponentText: WideString;
begin
  Current := Token;
  Result := False;
  Sign := 1;
  if Current = nil then Exit;
  if Current.TokenKind = token_minus then
  begin
    Sign := -1;
    Current := Current.Next;
    if Current = nil then Exit;
  end;
  if Current.TokenKind <> token_unquoted_text then Exit;
  if not IsScriptIntegerText(Current.Text) then Exit;
  Value := ScriptStringToInt(Current.Text);
  Current := Current.Next;
  if Current = nil then Exit;
  if Current.TokenKind <> token_dot then Exit;
  Current := Current.Next;
  if Current = nil then Exit;
  if Current.TokenKind <> token_unquoted_text then Exit;
  Count := Length(Current.Text);
  Fraction := 0;
  i := 0;
  while i < Count do
  begin
    C := Current.Text[i + 1];
    if (C >= '0') and (C <= '9') then Fraction := Fraction * 10 + (Ord(C) - Ord('0'))
    else if (C = 'e') or (C = 'E') then Break
    else Exit;
    Inc(i);
  end;
  if i < 1 then Exit;
  Value := Fraction / Power(10, i) + Value;
  Exponent := 0;
  if Count - 1 > i then
  begin
    ExponentText := Copy(Current.Text, i + 2, Count - i - 1);
    if not IsScriptIntegerText(ExponentText) then Exit;
    Exponent := ScriptStringToInt(ExponentText);
    Current := Current.Next;
  end
  else if i = Count - 1 then
  begin
    Current := Current.Next;
    if (Current = nil) or (Current.Next = nil) or
       (Current.Next.TokenKind <> token_unquoted_text) then Exit;
    if not IsScriptIntegerText(Current.Next.Text) then Exit;
    if Current.TokenKind = token_minus then Exponent := -ScriptStringToInt(Current.Next.Text)
    else if Current.TokenKind = token_plus then Exponent := ScriptStringToInt(Current.Next.Text)
    else Exit;
    Current := Current.Next.Next;
  end
  else Current := Current.Next;
  if Exponent > 0 then Value := Power(10, Exponent) * Value
  else if Exponent < 0 then Value := Value / Power(10, -Exponent);
  Value := Value * Sign;
  Token := Current;
  Result := True;
end;
{ @end $7A2F38 }

{ @routine $7A31F8 TryReadIntegerLiteral }
function TryReadIntegerLiteral(var Token: TCodeAnalyzerUnitEC; out Value: Integer): Boolean;
var
  Sign: Integer;
  Current: TCodeAnalyzerUnitEC;
begin
  Current := Token;
  Result := False;
  Sign := 1;
  if Current = nil then Exit;
  if Current.TokenKind = token_minus then
  begin
    Sign := -1;
    Current := Current.Next;
    if Current = nil then Exit;
  end;
  if Current.TokenKind <> token_unquoted_text then Exit;
  if not IsScriptIntegerText(Current.Text) then Exit;
  Value := ScriptStringToInt(Current.Text);
  Current := Current.Next;
  Value := Sign * Value;
  Token := Current;
  Result := True;
end;
{ @end $7A31F8 }

{ @routine $7A3258 TryReadStringLiteral }
function TryReadStringLiteral(var Token: TCodeAnalyzerUnitEC; var Value: WideString): Boolean;
var
  Current: TCodeAnalyzerUnitEC;
begin
  Current := Token;
  Result := False;
  if Current = nil then Exit;
  if Current.TokenKind <> token_string_literal then Exit;
  Value := Current.Text;
  Current := Current.Next;
  Token := Current;
  Result := True;
end;
{ @end $7A3258 }

{ @routine $7A3284 TryReadDwordLiteral }
function TryReadDwordLiteral(var Token: TCodeAnalyzerUnitEC; out Value: Dword): Boolean;
var
  Current: TCodeAnalyzerUnitEC;
  C: WideChar;
  Count, i: Integer;
begin
  Value := 0;
  Current := Token;
  Result := False;
  if Current = nil then Exit;
  if Current.TokenKind <> token_unquoted_text then Exit;
  Count := Length(Current.Text);
  if Count < 2 then Exit;
  C := Current.Text[Count];
  if (C = 'h') or (C = 'H') then
    for i := 0 to Count - 2 do
    begin
      C := Current.Text[i + 1];
      if (C >= '0') and (C <= '9') then Value := Value * 16 + Dword(Ord(C) - Ord('0'))
      else if (C >= 'a') and (C <= 'f') then Value := Value * 16 + Dword(Ord(C) + 10 - Ord('a'))
      else if (C >= 'A') and (C <= 'F') then Value := Value * 16 + Dword(Ord(C) + 10 - Ord('A'))
      else Exit;
    end
  else if (C = 'b') or (C = 'B') then
    for i := 0 to Count - 2 do
    begin
      C := Current.Text[i + 1];
      if (C >= '0') and (C <= '1') then Value := Value * 2 + Dword(Ord(C) - Ord('0'))
      else Exit;
    end
  else Exit;
  Current := Current.Next;
  Token := Current;
  Result := True;
end;
{ @end $7A3284 }

{ @routine $7A33A0 TryReadMemberName }
function TryReadMemberName(var Token: TCodeAnalyzerUnitEC; var Name: WideString): Boolean;
begin
  Name := '';
  while (Token.TokenKind = token_unquoted_text) and IsNonIntegerScriptText(Token.Text) do
  begin
    Name := Name + Token.Text;
    Token := Token.Next;
    if (Token = nil) or (Token.TokenKind <> token_dot) then Break;
    Name := Name + '.';
    Token := Token.Next;
    if (Token = nil) or (Token.TokenKind <> token_unquoted_text) or not IsNonIntegerScriptText(Token.Text) then
    begin
      Name := '';
      Break;
    end;
  end;
  Result := Name <> '';
end;
{ @end $7A33A0 }

{ @routine $7A3434 TVarEC_Create }
constructor TVarEC.Create(InitialKind: TScriptValueKind);
begin
  inherited Create;
  Kind := InitialKind;
  if InitialKind = value_script_function then FunctionValue := TCodeEC.Create;
end;
{ @end $7A3434 }

{ @routine $7A348C TVarEC_Destroy }
destructor TVarEC.Destroy;
begin
  if FunctionValue <> nil then
  begin
    FunctionValue.Free;
    FunctionValue := nil;
  end;
  LibraryFunData := nil;
  inherited Destroy;
end;
{ @end $7A348C }

{ @routine $7A34D0 TVarEC_ConvertToKind }
procedure TVarEC.ConvertToKind(NewKind: TScriptValueKind);
begin
  if FunctionValue <> nil then
  begin
    FunctionValue.Free;
    FunctionValue := nil;
  end;
  if NewKind = value_int32 then
  begin
    if Kind <> value_int32 then
    begin
      if Kind = value_uint32 then IntValue := Integer(DwordValue)
      else if Kind = value_float64 then IntValue := Trunc(FloatValue)
      else if Kind = value_string then IntValue := ScriptStringToInt(StringValue)
      else IntValue := 0;
    end;
    DwordValue := 0;
    FloatValue := 0;
    StringValue := '';
    ExternFunValue := nil;
    LibraryFunData := nil;
    FunctionValue := nil;
    ClassValue := nil;
    ArrayValue := nil;
    RefValue := nil;
  end
  else if NewKind = value_uint32 then
  begin
    if Kind = value_int32 then DwordValue := Dword(IntValue)
    else if Kind <> value_uint32 then
    begin
      if Kind = value_float64 then DwordValue := Dword(Trunc(FloatValue))
      else if Kind = value_string then DwordValue := Dword(ScriptStringToInt(StringValue))
      else DwordValue := 0;
    end;
    IntValue := 0;
    FloatValue := 0;
    StringValue := '';
    ExternFunValue := nil;
    LibraryFunData := nil;
    FunctionValue := nil;
    ClassValue := nil;
    ArrayValue := nil;
    RefValue := nil;
  end
  else if NewKind = value_float64 then
  begin
    if Kind = value_int32 then FloatValue := IntValue
    else if Kind = value_uint32 then FloatValue := DwordValue
    else if Kind <> value_float64 then
    begin
      if Kind = value_string then FloatValue := ScriptStringToFloat(StringValue)
      else FloatValue := 0;
    end;
    IntValue := 0;
    DwordValue := 0;
    StringValue := '';
    ExternFunValue := nil;
    LibraryFunData := nil;
    FunctionValue := nil;
    ClassValue := nil;
    ArrayValue := nil;
    RefValue := nil;
  end
  else if NewKind = value_string then
  begin
    if Kind = value_int32 then StringValue := IntToStr(IntValue)
    else if Kind = value_uint32 then StringValue := IntToStr(Int64(DwordValue))
    else if Kind = value_float64 then
    begin
      try
        StringValue := ScriptFloatToString(FloatValue);
      except
        StringValue := '';
      end;
    end
    else if Kind <> value_string then StringValue := '';
    IntValue := 0;
    DwordValue := 0;
    FloatValue := 0;
    ExternFunValue := nil;
    LibraryFunData := nil;
    FunctionValue := nil;
    ClassValue := nil;
    ArrayValue := nil;
    RefValue := nil;
  end
  else if NewKind = value_host_function then
  begin
    if Kind <> value_host_function then ExternFunValue := nil;
    IntValue := 0;
    DwordValue := 0;
    FloatValue := 0;
    StringValue := '';
    LibraryFunData := nil;
    FunctionValue := nil;
    ClassValue := nil;
    ArrayValue := nil;
    RefValue := nil;
  end
  else if NewKind = value_library_function then
  begin
    if Kind <> value_library_function then LibraryFunData := nil;
    IntValue := 0;
    DwordValue := 0;
    FloatValue := 0;
    StringValue := '';
    ExternFunValue := nil;
    FunctionValue := nil;
    ClassValue := nil;
    ArrayValue := nil;
    RefValue := nil;
  end
  else if NewKind = value_script_function then
  begin
    IntValue := 0;
    DwordValue := 0;
    FloatValue := 0;
    StringValue := '';
    ExternFunValue := nil;
    LibraryFunData := nil;
    if FunctionValue <> nil then FunctionValue.Free;
    FunctionValue := TCodeEC.Create;
    ClassValue := nil;
    ArrayValue := nil;
    RefValue := nil;
  end
  else if NewKind = value_class then
  begin
    if (Kind <> value_class) and (ClassValue <> nil) then
    begin
      ClassValue.Free;
      ClassValue := nil;
    end;
    IntValue := 0;
    DwordValue := 0;
    FloatValue := 0;
    StringValue := '';
    ExternFunValue := nil;
    LibraryFunData := nil;
    FunctionValue := nil;
    ArrayValue := nil;
    RefValue := nil;
  end
  else if NewKind = value_array then
  begin
    if Kind <> value_array then ArrayValue := nil;
    IntValue := 0;
    DwordValue := 0;
    FloatValue := 0;
    StringValue := '';
    ExternFunValue := nil;
    LibraryFunData := nil;
    FunctionValue := nil;
    ClassValue := nil;
    RefValue := nil;
  end
  else if NewKind = value_reference then
  begin
    if Kind <> value_reference then RefValue := nil;
    IntValue := 0;
    DwordValue := 0;
    FloatValue := 0;
    StringValue := '';
    ExternFunValue := nil;
    LibraryFunData := nil;
    FunctionValue := nil;
    ClassValue := nil;
    ArrayValue := nil;
  end;
  Kind := NewKind;
end;
{ @end $7A34D0 }

{ @routine $7A3B68 TVarEC_ResetKind }
procedure TVarEC.ResetKind(NewKind: TScriptValueKind);
begin
  if FunctionValue <> nil then
  begin
    FunctionValue.Free;
    FunctionValue := nil;
  end;
  if Kind = value_reference then
  begin
    if RefValue <> nil then RefValue.ResetKind(NewKind);
  end
  else
  begin
    Kind := NewKind;
    IntValue := 0;
    DwordValue := 0;
    FloatValue := 0;
    StringValue := '';
    ExternFunValue := nil;
    LibraryFunData := nil;
    FunctionValue := nil;
    ClassValue := nil;
    ArrayValue := nil;
    RefValue := nil;
    if NewKind = value_script_function then FunctionValue := TCodeEC.Create;
  end;
end;
{ @end $7A3B68 }

{ @routine $7A3BF4 TVarEC_RealVType }
function TVarEC.RealVType: TScriptValueKind;
var
  Value: TVarEC;
begin
  Value := Resolve;
  if Value = nil then Result := value_reference
  else Result := Value.Kind;
end;
{ @end $7A3BF4 }

{ @routine $7A3C08 TVarEC_AssignFrom }
procedure TVarEC.AssignFrom(Source: TVarEC; CopyArrays: Boolean);
var
  i: Integer;
begin
  if FunctionValue <> nil then
  begin
    FunctionValue.Free;
    FunctionValue := nil;
  end;
  Name := Source.Name;
  Kind := Source.Kind;
  IntValue := Source.IntValue;
  DwordValue := Source.DwordValue;
  FloatValue := Source.FloatValue;
  StringValue := Source.StringValue;
  ExternFunValue := Source.ExternFunValue;
  ClassValue := Source.ClassValue;
  RefValue := Source.RefValue;
  if (Source.ArrayValue <> nil) and CopyArrays then
  begin
    if GetArray = nil then SetArray(TVarArrayEC.Create);
    if GetArray.Count > 0 then GetArray.Clear;
    GetArray.CopyFrom(Source.AsArray, True);
  end
  else ArrayValue := Source.ArrayValue;
  LibraryFunData := nil;
  if Source.LibraryFunData <> nil then
  begin
    SetLength(LibraryFunData, High(Source.LibraryFunData) + 1);
    for i := 0 to High(LibraryFunData) do LibraryFunData[i] := Source.LibraryFunData[i];
  end;
  FunctionValue := nil;
  if Source.FunctionValue <> nil then
  begin
    FunctionValue := TCodeEC.Create;
    FunctionValue.CopyFrom(Source.FunctionValue);
  end;
end;
{ @end $7A3C08 }

{ @routine $7A3D50 TVarEC_IsEmpty }
function TVarEC.IsEmpty: Boolean;
begin
  Result := Kind = value_empty;
end;
{ @end $7A3D50 }

{ @routine $7A3D58 TVarEC_GetInt }
function TVarEC.GetInt: Integer;
begin
  if Kind = value_empty then Result := 0
  else if Kind = value_int32 then Result := IntValue
  else if Kind = value_uint32 then Result := Integer(DwordValue)
  else if Kind = value_float64 then Result := Trunc(FloatValue)
  else if Kind = value_string then Result := ScriptStringToInt(StringValue)
  else if Kind = value_host_function then Result := 0
  else if Kind = value_library_function then Result := 0
  else if Kind = value_script_function then Result := 0
  else if Kind = value_class then Result := 0
  else if Kind = value_array then Result := 0
  else if Kind = value_reference then
  begin
    if RefValue = nil then Result := 0
    else Result := RefValue.AsInteger;
  end
  else raise ExceptionExpressionEC.Create('Type error');
end;
{ @end $7A3D58 }

{ @routine $7A3E00 TVarEC_GetDword }
function TVarEC.GetDword: Dword;
begin
  if Kind = value_empty then Result := 0
  else if Kind = value_int32 then Result := Dword(IntValue)
  else if Kind = value_uint32 then Result := DwordValue
  else if Kind = value_float64 then Result := Dword(Trunc(FloatValue))
  else if Kind = value_string then Result := Dword(ScriptStringToInt(StringValue))
  else if Kind = value_host_function then Result := 0
  else if Kind = value_library_function then Result := 0
  else if Kind = value_script_function then Result := 0
  else if Kind = value_class then Result := 0
  else if Kind = value_array then Result := 0
  else if Kind = value_reference then
  begin
    if RefValue = nil then Result := 0
    else Result := RefValue.AsInteger;
  end
  else raise ExceptionExpressionEC.Create('Type error');
end;
{ @end $7A3E00 }

{ @routine $7A3EA8 TVarEC_GetFloat }
function TVarEC.GetFloat: Double;
begin
  if Kind = value_empty then Result := 0
  else if Kind = value_int32 then Result := IntValue
  else if Kind = value_uint32 then Result := DwordValue
  else if Kind = value_float64 then Result := FloatValue
  else if Kind = value_string then Result := ScriptStringToFloat(StringValue)
  else if Kind = value_host_function then Result := 0
  else if Kind = value_library_function then Result := 0
  else if Kind = value_script_function then Result := 0
  else if Kind = value_class then Result := 0
  else if Kind = value_array then Result := 0
  else if Kind = value_reference then
  begin
    if RefValue = nil then Result := 0
    else Result := RefValue.AsFloat;
  end
  else raise ExceptionExpressionEC.Create('Type error');
end;
{ @end $7A3EA8 }

{ @routine $7A3FC4 TVarEC_GetString }
function TVarEC.GetString: WideString;
begin
  if Kind = value_empty then Result := ''
  else if Kind = value_int32 then Result := IntToStr(IntValue)
  else if Kind = value_uint32 then Result := IntToStr(Int64(DwordValue))
  else if Kind = value_float64 then Result := ScriptFloatToString(FloatValue)
  else if Kind = value_string then Result := StringValue
  else if Kind = value_host_function then Result := ''
  else if Kind = value_library_function then Result := StringValue
  else if Kind = value_script_function then Result := ''
  else if Kind = value_class then Result := ''
  else if Kind = value_array then Result := ''
  else if Kind = value_reference then
  begin
    if RefValue = nil then Result := ''
    else Result := RefValue.AsString;
  end
  else raise ExceptionExpressionEC.Create('Type error');
end;
{ @end $7A3FC4 }

{ @routine $7A4110 TVarEC_GetExternFun }
function TVarEC.GetExternFun: Pointer;
begin
  if Kind = value_empty then Result := nil
  else if Kind = value_int32 then Result := nil
  else if Kind = value_uint32 then Result := nil
  else if Kind = value_float64 then Result := nil
  else if Kind = value_string then Result := nil
  else if Kind = value_host_function then Result := ExternFunValue
  else if Kind = value_library_function then Result := nil
  else if Kind = value_script_function then Result := nil
  else if Kind = value_class then Result := nil
  else if Kind = value_array then Result := nil
  else if Kind = value_reference then
  begin
    if RefValue = nil then Result := nil
    else Result := RefValue.AsExternFun;
  end
  else raise ExceptionExpressionEC.Create('Type error');
end;
{ @end $7A4110 }

{ @routine $7A41B4 TVarEC_GetFunction }
function TVarEC.GetFunction: TCodeEC;
begin
  if Kind = value_empty then Result := nil
  else if Kind = value_int32 then Result := nil
  else if Kind = value_uint32 then Result := nil
  else if Kind = value_float64 then Result := nil
  else if Kind = value_string then Result := nil
  else if Kind = value_host_function then Result := nil
  else if Kind = value_library_function then Result := nil
  else if Kind = value_script_function then Result := FunctionValue
  else if Kind = value_class then Result := nil
  else if Kind = value_array then Result := nil
  else if Kind = value_reference then
  begin
    if RefValue = nil then Result := nil
    else Result := RefValue.AsFunction;
  end
  else raise ExceptionExpressionEC.Create('Type error');
end;
{ @end $7A41B4 }

{ @routine $7A4258 TVarEC_GetClass }
function TVarEC.GetClass: TCodeEC;
begin
  if Kind = value_empty then Result := nil
  else if Kind = value_int32 then Result := nil
  else if Kind = value_uint32 then Result := nil
  else if Kind = value_float64 then Result := nil
  else if Kind = value_string then Result := nil
  else if Kind = value_host_function then Result := nil
  else if Kind = value_library_function then Result := nil
  else if Kind = value_script_function then Result := nil
  else if Kind = value_class then Result := ClassValue
  else if Kind = value_array then Result := nil
  else if Kind = value_reference then
  begin
    if RefValue = nil then Result := nil
    else Result := RefValue.AsFunction;
  end
  else raise ExceptionExpressionEC.Create('Type error');
end;
{ @end $7A4258 }

{ @routine $7A42FC TVarEC_GetArray }
function TVarEC.GetArray: TVarArrayEC;
begin
  if Kind = value_empty then Result := nil
  else if Kind = value_int32 then Result := nil
  else if Kind = value_uint32 then Result := nil
  else if Kind = value_float64 then Result := nil
  else if Kind = value_string then Result := nil
  else if Kind = value_host_function then Result := nil
  else if Kind = value_library_function then Result := nil
  else if Kind = value_script_function then Result := nil
  else if Kind = value_class then Result := nil
  else if Kind = value_array then Result := ArrayValue
  else if Kind = value_reference then
  begin
    if RefValue = nil then Result := nil
    else Result := RefValue.AsArray;
  end
  else raise ExceptionExpressionEC.Create('Type error');
end;
{ @end $7A42FC }

{ @routine $7A43A0 TVarEC_SetInt }
procedure TVarEC.SetInt(Value: Integer);
begin
  if Kind = value_empty then
  begin
    ResetKind(value_int32);
    IntValue := Value;
  end
  else if Kind = value_int32 then
    IntValue := Value
  else if Kind = value_uint32 then
    DwordValue := Dword(Value)
  else if Kind = value_float64 then
    FloatValue := Value
  else if Kind = value_string then
    StringValue := IntToStr(Value)
  else if Kind = value_host_function then
    ExternFunValue := nil
  else if Kind = value_library_function then
    LibraryFunData := nil
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
    ClassValue := nil
  else if Kind = value_array then
    ArrayValue := nil
  else if Kind = value_reference then
  begin
    if RefValue <> nil then RefValue.AsInteger := Value
    else raise ExceptionExpressionEC.Create('Type error');
  end;
end;
{ @end $7A43A0 }

{ @routine $7A44B8 TVarEC_SetDword }
procedure TVarEC.SetDword(Value: Dword);
begin
  if Kind = value_empty then
  begin
    ResetKind(value_uint32);
    DwordValue := Value;
  end
  else if Kind = value_int32 then
    IntValue := Integer(Value)
  else if Kind = value_uint32 then
    DwordValue := Value
  else if Kind = value_float64 then
    FloatValue := Value
  else if Kind = value_string then
    StringValue := IntToStr(Int64(Value))
  else if Kind = value_host_function then
    ExternFunValue := nil
  else if Kind = value_library_function then
    LibraryFunData := nil
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
    ClassValue := nil
  else if Kind = value_array then
    ArrayValue := nil
  else if Kind = value_reference then
  begin
    if RefValue <> nil then RefValue.AsInteger := Integer(Value)
    else raise ExceptionExpressionEC.Create('Type error');
  end;
end;
{ @end $7A44B8 }

{ @routine $7A45DC TVarEC_SetFloat }
procedure TVarEC.SetFloat(Value: Double);
begin
  if Kind = value_empty then
  begin
    ResetKind(value_float64);
    FloatValue := Value;
  end
  else if Kind = value_int32 then
    IntValue := Trunc(Value)
  else if Kind = value_uint32 then
    DwordValue := Dword(Trunc(Value))
  else if Kind = value_float64 then
    FloatValue := Value
  else if Kind = value_string then
    StringValue := ScriptFloatToString(Value)
  else if Kind = value_host_function then
    ExternFunValue := nil
  else if Kind = value_library_function then
    LibraryFunData := nil
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
    ClassValue := nil
  else if Kind = value_array then
    ArrayValue := nil
  else if Kind = value_reference then
  begin
    if RefValue <> nil then RefValue.AsFloat := Value
    else raise ExceptionExpressionEC.Create('Type error');
  end;
end;
{ @end $7A45DC }

{ @routine $7A4710 TVarEC_SetString }
procedure TVarEC.SetString(const Value: WideString);
begin
  if Kind = value_empty then
  begin
    ResetKind(value_string);
    StringValue := Value;
  end
  else if Kind = value_int32 then
    IntValue := ScriptStringToInt(Value)
  else if Kind = value_uint32 then
    DwordValue := Dword(ScriptStringToInt(Value))
  else if Kind = value_float64 then
    FloatValue := ScriptStringToFloat(Value)
  else if Kind = value_string then
    StringValue := Value
  else if Kind = value_host_function then
    ExternFunValue := nil
  else if Kind = value_library_function then
    StringValue := Value
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
    ClassValue := nil
  else if Kind = value_array then
    ArrayValue := nil
  else if Kind = value_reference then
  begin
    if RefValue <> nil then RefValue.AsString := Value
    else raise ExceptionExpressionEC.Create('Type error');
  end;
end;
{ @end $7A4710 }

{ @routine $7A47F4 TVarEC_SetExternFun }
procedure TVarEC.SetExternFun(Value: Pointer);
begin
  if Kind = value_empty then
  begin
    ResetKind(value_host_function);
    ExternFunValue := Value;
  end
  else if Kind = value_int32 then
    IntValue := 0
  else if Kind = value_uint32 then
    DwordValue := 0
  else if Kind = value_float64 then
    FloatValue := 0
  else if Kind = value_string then
    StringValue := ''
  else if Kind = value_host_function then
    ExternFunValue := Value
  else if Kind = value_library_function then
    LibraryFunData := nil
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
    ClassValue := nil
  else if Kind = value_array then
    ArrayValue := nil
  else if Kind = value_reference then
  begin
    if RefValue <> nil then RefValue.AsExternFun := Value
    else raise ExceptionExpressionEC.Create('Type error');
  end;
end;
{ @end $7A47F4 }

{ @routine $7A48C0 TVarEC_SetFunction }
procedure TVarEC.SetFunction(Value: TCodeEC);
begin
  if Kind = value_empty then
  begin
  end
  else if Kind = value_int32 then
    IntValue := 0
  else if Kind = value_uint32 then
    DwordValue := 0
  else if Kind = value_float64 then
    FloatValue := 0
  else if Kind = value_string then
    StringValue := ''
  else if Kind = value_host_function then
    ExternFunValue := nil
  else if Kind = value_library_function then
    LibraryFunData := nil
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
    ClassValue := nil
  else if Kind = value_array then
    ArrayValue := nil
  else if Kind = value_reference then
  begin
    if RefValue <> nil then RefValue.AsFunction := Value
    else raise ExceptionExpressionEC.Create('Type error');
  end;
end;
{ @end $7A48C0 }

{ @routine $7A497C TVarEC_SetClass }
procedure TVarEC.SetClass(Value: TCodeEC);
begin
  if Kind = value_empty then
  begin
    ResetKind(value_class);
    ClassValue := Value;
  end
  else if Kind = value_int32 then
    IntValue := 0
  else if Kind = value_uint32 then
    DwordValue := 0
  else if Kind = value_float64 then
    FloatValue := 0
  else if Kind = value_string then
    StringValue := ''
  else if Kind = value_host_function then
    ExternFunValue := nil
  else if Kind = value_library_function then
    LibraryFunData := nil
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
    ClassValue := Value
  else if Kind = value_array then
    ArrayValue := nil
  else if Kind = value_reference then
  begin
    if RefValue <> nil then RefValue.AsFunction := Value
    else raise ExceptionExpressionEC.Create('Type error');
  end;
end;
{ @end $7A497C }

{ @routine $7A4A48 TVarEC_SetArray }
procedure TVarEC.SetArray(Value: TVarArrayEC);
begin
  if Kind = value_empty then
  begin
    ResetKind(value_array);
    ArrayValue := Value;
  end
  else if Kind = value_int32 then
    IntValue := 0
  else if Kind = value_uint32 then
    DwordValue := 0
  else if Kind = value_float64 then
    FloatValue := 0
  else if Kind = value_string then
    StringValue := ''
  else if Kind = value_host_function then
    ExternFunValue := nil
  else if Kind = value_library_function then
    LibraryFunData := nil
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
    ClassValue := nil
  else if Kind = value_array then
    ArrayValue := Value
  else if Kind = value_reference then
  begin
    if RefValue <> nil then RefValue.AsArray := Value
    else raise ExceptionExpressionEC.Create('Type error');
  end;
end;
{ @end $7A4A48 }

{ @routine $7A4B14 TVarEC_SetRef }
procedure TVarEC.SetRef(Value: TVarEC);
begin
  if Kind = value_empty then
  begin
    ResetKind(value_reference);
    RefValue := Value;
  end
  else if Kind = value_int32 then
    IntValue := 0
  else if Kind = value_uint32 then
    DwordValue := 0
  else if Kind = value_float64 then
    FloatValue := 0
  else if Kind = value_string then
    StringValue := ''
  else if Kind = value_host_function then
    ExternFunValue := nil
  else if Kind = value_library_function then
    LibraryFunData := nil
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
    ClassValue := nil
  else if Kind = value_array then
    ArrayValue := nil
  else if Kind = value_reference then
    RefValue := Value
  else raise ExceptionExpressionEC.Create('Type error');
end;
{ @end $7A4B14 }

{ @routine $7A4BD4 TVarEC_Resolve }
function TVarEC.Resolve: TVarEC;
begin
  Result := Self;
  while (Result <> nil) and (Result.Kind = value_reference) do Result := Result.RefValue;
end;
{ @end $7A4BD4 }

{ @routine $7A4BE4 TVarEC_PackAnsiString }
procedure TVarEC.PackAnsiString;
var
  Text: AnsiString;
  i, Count: Integer;
  Dest: PAnsiChar;
begin
  ConvertToKind(value_string);
  Count := Length(StringValue);
  if Count > 0 then
  begin
    Text := StringValue;
    Dest := PAnsiChar(PWideChar(StringValue));
    for i := 0 to Count - 1 + 1 do
    begin
      Dest^ := Text[i + 1];
      Inc(Dest);
    end;
    if Odd(Count) then SetLength(StringValue, (Count shr 1) + 1)
    else SetLength(StringValue, Count shr 1);
  end;
end;
{ @end $7A4BE4 }

{ @routine $7A4C90 TVarEC_UnpackAnsiString }
procedure TVarEC.UnpackAnsiString;
var
  Text: AnsiString;
  Count: Integer;
begin
  if Kind <> value_string then ConvertToKind(value_string)
  else
  begin
    Count := Length(StringValue);
    if Count > 0 then
    begin
      Text := PAnsiChar(PWideChar(StringValue));
      StringValue := Text;
    end;
  end;
end;
{ @end $7A4C90 }

{ @routine $7A4D04 FreeScriptArrayTree }
procedure FreeScriptArrayTree(Values: TVarArrayEC);
var
  i, Count: Integer;
  Item: TVarEC;
begin
  Count := Values.Count;
  for i := 0 to Count - 1 do
  begin
    Item := Values[i];
    if (Item.Kind = value_array) and (Item.AsArray <> nil) then
    begin
      FreeScriptArrayTree(Item.AsArray);
      Item.AsArray := nil;
    end;
  end;
  Values.Free;
end;
{ @end $7A4D04 }

{ @routine $7A4D58 GrowScriptArray }
procedure GrowScriptArray(Values: TVarArrayEC; Dimensions: array of Integer; DimensionIndex: Integer);
var
  i, Count: Integer;
  Item: TVarEC;
begin
  Count := Dimensions[DimensionIndex];
  if High(Dimensions) = DimensionIndex then
  begin
    for i := Values.Count to Count - 1 do Values.Add('', value_empty);
  end
  else
  begin
    for i := Values.Count to Count - 1 do
    begin
      Item := Values.Add('', value_array);
      Item.AsArray := TVarArrayEC.Create;
      GrowScriptArray(Item.AsArray, Dimensions, DimensionIndex + 1);
    end;
  end;
end;
{ @end $7A4D58 }

{ @routine $7A4E9C ResizeScriptArray }
procedure ResizeScriptArray(Values: TVarArrayEC; Count: Integer);
var
  i, OldCount: Integer;
  Item: TVarEC;
  Dimensions: array of Integer;

  // @nested $7A4E24 CollectScriptArrayDimensions
  procedure CollectScriptArrayDimensions(Values: TVarArrayEC); // @addr $7A4E24 @note "Nested in ResizeScriptArray; collects dimensions by following each first child."
  begin
    SetLength(Dimensions, High(Dimensions) + 1 + 1);
    Dimensions[High(Dimensions)] := Values.Count;
    if (Values.Count > 0) and (Values[0].ValueKind = value_array) then
      CollectScriptArrayDimensions(Values[0].AsArray);
  end;

begin
  OldCount := Values.Count;
  if Count = OldCount then Exit;
  if Count < OldCount then
  begin
    for i := Count to OldCount - 1 do
    begin
      Item := Values[i];
      if (Item.Kind = value_array) and (Item.AsArray <> nil) then FreeScriptArrayTree(Item.AsArray);
    end;
    for i := OldCount - 1 downto Count do Values.Delete(i);
  end
  else
  begin
    Dimensions := nil;
    CollectScriptArrayDimensions(Values);
    Dimensions[0] := Count;
    GrowScriptArray(Values, Dimensions, 0);
  end;
end;
{ @end $7A4E9C }

{ @routine $7A4F94 TVarEC_CreateArray }
procedure TVarEC.CreateArray(Dimensions: array of Integer);
begin
  ResetKind(value_array);
  ArrayValue := TVarArrayEC.Create;
  GrowScriptArray(ArrayValue, Dimensions, 0);
end;
{ @end $7A4F94 }

{ @routine $7A4FE8 TVarEC_ResizeArray }
procedure TVarEC.ResizeArray(Count, Dimension: Integer);
begin
  if RealVType = value_array then
  begin
    if Count <= 0 then FreeArray
    else if Dimension <= 0 then
    begin
      if GetArray = nil then CreateArray([Count])
      else ResizeScriptArray(GetArray, Count);
    end;
  end;
end;
{ @end $7A4FE8 }

{ @routine $7A503C TVarEC_FreeArray }
procedure TVarEC.FreeArray;
begin
  if (RealVType = value_array) and (GetArray <> nil) then
  begin
    FreeScriptArrayTree(GetArray);
    SetArray(nil);
  end;
end;
{ @end $7A503C }

{ @routine $7A506C TVarEC_OAdd }
procedure TVarEC.OAdd(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Left.AsInteger + Right.AsInteger);
      value_uint32: SetDword(Left.AsDword + Right.AsDword);
      value_float64: SetFloat(Left.AsFloat + Right.AsFloat);
      value_string: SetString(Left.AsString + Right.AsString);
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OAdd');
    end;
  end;
end;
{ @end $7A506C }

{ @routine $7A5208 TVarEC_OSub }
procedure TVarEC.OSub(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Left.AsInteger - Right.AsInteger);
      value_uint32: SetDword(Left.AsDword - Right.AsDword);
      value_float64: SetFloat(Left.AsFloat - Right.AsFloat);
      value_string: SetString(Left.AsString + Right.AsString);
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OSub');
    end;
  end;
end;
{ @end $7A5208 }

{ @routine $7A53A4 TVarEC_OMul }
procedure TVarEC.OMul(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Left.AsInteger * Right.AsInteger);
      value_uint32: SetDword(Left.AsDword * Right.AsDword);
      value_float64: SetFloat(Left.AsFloat * Right.AsFloat);
      value_string: SetString(Left.AsString + Right.AsString);
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OMul');
    end;
  end;
end;
{ @end $7A53A4 }

{ @routine $7A5540 TVarEC_ODiv }
procedure TVarEC.ODiv(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Left.AsInteger div Right.AsInteger);
      value_uint32: SetDword(Left.AsDword div Right.AsDword);
      value_float64: SetFloat(Left.AsFloat / Right.AsFloat);
      value_string: SetString(Left.AsString + Right.AsString);
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('ODiv');
    end;
  end;
end;
{ @end $7A5540 }

{ @routine $7A56E8 TVarEC_OMod }
procedure TVarEC.OMod(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Left.AsInteger mod Right.AsInteger);
      value_uint32: SetDword(Left.AsDword mod Right.AsDword);
      value_float64: SetFloat(Trunc(Left.AsFloat) mod Trunc(Right.AsFloat));
      value_string: SetString('');
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OMod');
    end;
  end;
end;
{ @end $7A56E8 }

{ @routine $7A5844 TVarEC_OBitAnd }
procedure TVarEC.OBitAnd(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Left.AsInteger and Right.AsInteger);
      value_uint32: SetDword(Left.AsDword and Right.AsDword);
      value_float64: SetFloat(Trunc(Left.AsFloat) and Trunc(Right.AsFloat));
      value_string: SetString('');
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OBitAnd');
    end;
  end;
end;
{ @end $7A5844 }

{ @routine $7A59A0 TVarEC_OBitOr }
procedure TVarEC.OBitOr(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Left.AsInteger or Right.AsInteger);
      value_uint32: SetDword(Left.AsDword or Right.AsDword);
      value_float64: SetFloat(Trunc(Left.AsFloat) or Trunc(Right.AsFloat));
      value_string: SetString('');
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OBitOr');
    end;
  end;
end;
{ @end $7A59A0 }

{ @routine $7A5AFC TVarEC_OBitXor }
procedure TVarEC.OBitXor(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Left.AsInteger xor Right.AsInteger);
      value_uint32: SetDword(Left.AsDword xor Right.AsDword);
      value_float64: SetFloat(Trunc(Left.AsFloat) xor Trunc(Right.AsFloat));
      value_string: SetString('');
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OBitXor');
    end;
  end;
end;
{ @end $7A5AFC }

{ @routine $7A5C58 TVarEC_OAnd }
procedure TVarEC.OAnd(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Ord((Left.AsInteger <> 0) and (Right.AsInteger <> 0)));
      value_uint32: SetDword(Ord((Left.AsDword <> 0) and (Right.AsDword <> 0)));
      value_float64: SetFloat(Integer((Left.AsFloat <> 0) and (Right.AsFloat <> 0)));
      value_string: SetString('');
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OAnd');
    end;
  end;
end;
{ @end $7A5C58 }

{ @routine $7A5DD0 TVarEC_OOr }
procedure TVarEC.OOr(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Ord((Left.AsInteger <> 0) or (Right.AsInteger <> 0)));
      value_uint32: SetDword(Ord((Left.AsDword <> 0) or (Right.AsDword <> 0)));
      value_float64: SetFloat(Integer((Left.AsFloat <> 0) or (Right.AsFloat <> 0)));
      value_string: SetString('');
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OOr');
    end;
  end;
end;
{ @end $7A5DD0 }

{ @routine $7A5F44 TVarEC_OShl }
procedure TVarEC.OShl(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Left.AsInteger shl Right.AsInteger);
      value_uint32: SetDword(Left.AsDword shl Right.AsDword);
      value_float64: SetFloat(Trunc(Left.AsFloat) shl Trunc(Right.AsFloat));
      value_string: SetString('');
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OShl');
    end;
  end;
end;
{ @end $7A5F44 }

{ @routine $7A609C TVarEC_OShr }
procedure TVarEC.OShr(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Left.AsInteger shr Right.AsInteger);
      value_uint32: SetDword(Left.AsDword shr Right.AsDword);
      value_float64: SetFloat(Trunc(Left.AsFloat) shr Trunc(Right.AsFloat));
      value_string: SetString('');
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OShr');
    end;
  end;
end;
{ @end $7A609C }

{ @routine $7A61F4 TVarEC_OEqual }
procedure TVarEC.OEqual(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Ord(Left.AsInteger = Right.AsInteger));
      value_uint32: SetDword(Ord(Left.AsDword = Right.AsDword));
      value_float64: SetFloat(Integer(Left.AsFloat = Right.AsFloat));
      value_string: SetString(IntToStr(Ord(Left.AsString = Right.AsString)));
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OEqual');
    end;
  end;
end;
{ @end $7A61F4 }

{ @routine $7A63DC TVarEC_ONotEqual }
procedure TVarEC.ONotEqual(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Ord(Left.AsInteger <> Right.AsInteger));
      value_uint32: SetDword(Ord(Left.AsDword <> Right.AsDword));
      value_float64: SetFloat(Integer(Left.AsFloat <> Right.AsFloat));
      value_string: SetString(IntToStr(Ord(Left.AsString <> Right.AsString)));
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('ONotEqual');
    end;
  end;
end;
{ @end $7A63DC }

{ @routine $7A65C8 TVarEC_OLess }
procedure TVarEC.OLess(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Ord(Left.AsInteger < Right.AsInteger));
      value_uint32: SetDword(Ord(Left.AsDword < Right.AsDword));
      value_float64: SetFloat(Integer(Left.AsFloat < Right.AsFloat));
      value_string: SetString(IntToStr(Ord(Left.AsString < Right.AsString)));
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OLess');
    end;
  end;
end;
{ @end $7A65C8 }

{ @routine $7A67B0 TVarEC_OMore }
procedure TVarEC.OMore(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Ord(Left.AsInteger > Right.AsInteger));
      value_uint32: SetDword(Ord(Left.AsDword > Right.AsDword));
      value_float64: SetFloat(Integer(Left.AsFloat > Right.AsFloat));
      value_string: SetString(IntToStr(Ord(Left.AsString > Right.AsString)));
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OMore');
    end;
  end;
end;
{ @end $7A67B0 }

{ @routine $7A6998 TVarEC_OLessEqual }
procedure TVarEC.OLessEqual(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Ord(Left.AsInteger <= Right.AsInteger));
      value_uint32: SetDword(Ord(Left.AsDword <= Right.AsDword));
      value_float64: SetFloat(Integer(Left.AsFloat <= Right.AsFloat));
      value_string: SetString(IntToStr(Ord(Left.AsString <= Right.AsString)));
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OLessEqual');
    end;
  end;
end;
{ @end $7A6998 }

{ @routine $7A6B84 TVarEC_OMoreEqual }
procedure TVarEC.OMoreEqual(Left, Right: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Left.ValueKind);
  if RealVType <> value_empty then
  begin
    case Left.ValueKind of
      value_int32: SetInt(Ord(Left.AsInteger >= Right.AsInteger));
      value_uint32: SetDword(Ord(Left.AsDword >= Right.AsDword));
      value_float64: SetFloat(Integer(Left.AsFloat >= Right.AsFloat));
      value_string: SetString(IntToStr(Ord(Left.AsString >= Right.AsString)));
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OMoreEqual');
    end;
  end;
end;
{ @end $7A6B84 }

{ @routine $7A6D70 TVarEC_OMinus }
procedure TVarEC.OMinus(Value: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Value.ValueKind);
  if RealVType <> value_empty then
  begin
    case Value.ValueKind of
      value_int32: SetInt(-Value.AsInteger);
      value_uint32: SetDword(Dword(-Int64(Value.AsDword)));
      value_float64: SetFloat(-Value.AsFloat);
      value_string: SetString(Value.AsString);
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OMinus');
    end;
  end;
end;
{ @end $7A6D70 }

{ @routine $7A6ECC TVarEC_OBitNot }
procedure TVarEC.OBitNot(Value: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Value.ValueKind);
  if RealVType <> value_empty then
  begin
    case Value.ValueKind of
      value_int32: SetInt(not Value.AsInteger);
      value_uint32: SetDword(not Value.AsDword);
      value_float64: SetFloat(0);
      value_string: SetString('');
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('OBitNot');
    end;
  end;
end;
{ @end $7A6ECC }

{ @routine $7A6FD4 TVarEC_ONot }
procedure TVarEC.ONot(Value: TVarEC);
begin
  if RealVType = value_empty then ResetKind(Value.ValueKind);
  if RealVType <> value_empty then
  begin
    case Value.ValueKind of
      value_int32: SetInt(Ord(Value.AsInteger = 0));
      value_uint32: SetDword(Ord(Value.AsInteger = 0));
      value_float64: SetFloat(Integer(Value.AsFloat = 0));
      value_string: SetString('');
      value_host_function: SetExternFun(nil);
      value_script_function: SetFunction(nil);
      value_class: SetClass(nil);
      value_array: SetArray(nil);
    else raise ExceptionExpressionEC.Create('ONot');
    end;
  end;
end;
{ @end $7A6FD4 }

{ @routine $7A710C TVarEC_Assume }
procedure TVarEC.Assume(Source: TVarEC; CopyArrays: Boolean);
var
  Dest: TVarEC;
  i: Integer;
begin
  Dest := Self;
  if Kind = value_reference then
  begin
    Dest := Resolve;
    if Dest = nil then Exit;
  end;
  if (Dest.Kind = value_host_function) and (Source.Kind <> value_host_function) then
    raise Exception.Create('Error assigning to function ' + Dest.Name);
  if Dest.Kind = value_empty then Dest.ResetKind(Source.ValueKind);
  if Dest.Kind = value_empty then
  begin
  end
  else if Dest.Kind = value_int32 then Dest.AsInteger := Source.AsInteger
  else if Dest.Kind = value_uint32 then Dest.AsDword := Source.AsDword
  else if Dest.Kind = value_float64 then Dest.AsFloat := Source.AsFloat
  else if Dest.Kind = value_string then Dest.AsString := Source.AsString
  else if Dest.Kind = value_host_function then Dest.AsExternFun := Source.AsExternFun
  else if Dest.Kind = value_library_function then
  begin
    Dest.LibraryFunData := nil;
    if Source.LibraryFunData <> nil then
    begin
      SetLength(Dest.LibraryFunData, High(Source.LibraryFunData) + 1);
      for i := 0 to High(Dest.LibraryFunData) do Dest.LibraryFunData[i] := Source.LibraryFunData[i];
    end;
    Dest.AsString := Source.AsString;
  end
  else if Dest.Kind = value_script_function then Dest.AsFunction := Source.AsFunction
  else if Dest.Kind = value_class then Dest.AsClass := Source.AsClass
  else if Dest.Kind = value_array then
  begin
    if not CopyArrays then Dest.AsArray := Source.AsArray
    else
    begin
      if Dest.AsArray = nil then Dest.AsArray := TVarArrayEC.Create;
      if Dest.AsArray.Count > 0 then Dest.AsArray.Clear;
      Dest.AsArray.CopyFrom(Source.AsArray, True);
    end;
  end
  else raise ExceptionExpressionEC.Create('OAssume');
end;
{ @end $7A710C }

{ @routine $7A73D4 TVarEC_EqualsValue }
function TVarEC.EqualsValue(Other: TVarEC): Boolean;
begin
  case RealVType of
    value_empty: Result := IsEmpty = Other.IsEmpty;
    value_int32: Result := GetInt = Other.AsInteger;
    value_uint32: Result := GetDword = Other.AsDword;
    value_float64: Result := GetFloat = Other.AsFloat;
    value_string: Result := GetString = Other.AsString;
    value_host_function: Result := False;
    value_script_function: Result := False;
    value_class: Result := GetClass = Other.AsClass;
    value_array: Result := False;
  else raise ExceptionExpressionEC.Create('Equal');
  end;
end;
{ @end $7A73D4 }

{ @routine $7A754C TVarEC_LessThan }
function TVarEC.LessThan(Other: TVarEC): Boolean;
begin
  case RealVType of
    value_empty: Result := IsEmpty < Other.IsEmpty;
    value_int32: Result := GetInt < Other.AsInteger;
    value_uint32: Result := GetDword < Other.AsDword;
    value_float64: Result := GetFloat < Other.AsFloat;
    value_string: Result := GetString < Other.AsString;
    value_host_function: Result := False;
    value_script_function: Result := False;
    value_class: Result := False;
    value_array: Result := False;
  else raise ExceptionExpressionEC.Create('Less');
  end;
end;
{ @end $7A754C }

{ @routine $7A76AC TVarEC_GreaterThan }
function TVarEC.GreaterThan(Other: TVarEC): Boolean;
begin
  case RealVType of
    value_empty: Result := IsEmpty > Other.IsEmpty;
    value_int32: Result := GetInt > Other.AsInteger;
    value_uint32: Result := GetDword > Other.AsDword;
    value_float64: Result := GetFloat > Other.AsFloat;
    value_string: Result := GetString > Other.AsString;
    value_host_function: Result := False;
    value_script_function: Result := False;
    value_class: Result := False;
    value_array: Result := False;
  else raise ExceptionExpressionEC.Create('More');
  end;
end;
{ @end $7A76AC }

{ @routine $7A780C TVarEC_IsTrue }
function TVarEC.IsTrue: Boolean;
begin
  case RealVType of
    value_empty: Result := False;
    value_int32: Result := GetInt <> 0;
    value_uint32: Result := GetDword <> 0;
    value_float64: Result := GetFloat <> 0;
    value_string: Result := GetString <> '';
    value_host_function: Result := False;
    value_library_function: Result := Resolve.LibraryFunData <> nil;
    value_script_function: Result := False;
    value_class: Result := GetClass <> nil;
    value_array: Result := False;
  else raise ExceptionExpressionEC.Create('IsTrue');
  end;
end;
{ @end $7A780C }

{ @routine $7A793C TVarEC_SaveToBuffer }
procedure TVarEC.SaveToBuffer(Buffer: TBufEC);
begin
  Buffer.AddWideStringZ(Name);
  Buffer.AddAnsiChar(AnsiChar(Kind));
  if Kind = value_empty then
  begin
  end
  else if Kind = value_int32 then
  begin
    Buffer.AddIntegerValue(IntValue);
  end
  else if Kind = value_uint32 then
  begin
    Buffer.AddDWord(DwordValue);
  end
  else if Kind = value_float64 then
  begin
    Buffer.AddDouble(FloatValue);
  end
  else if Kind = value_string then
  begin
    Buffer.AddWideStringZ(StringValue);
  end
  else if Kind = value_host_function then
  begin
  end
  else if Kind = value_library_function then
  begin
  end
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
  begin
  end
  else if Kind = value_array then
  begin
    ArrayValue.SaveToBuffer(Buffer);
  end
  else if Kind = value_reference then
  begin
  end;
end;
{ @end $7A793C }

{ @routine $7A79C8 TVarEC_LoadFromBuffer }
procedure TVarEC.LoadFromBuffer(Buffer: TBufEC);
begin
  Name := Buffer.ReadWideString;
  ResetKind(TScriptValueKind(Buffer.GetByte));
  if Kind = value_empty then
  begin
  end
  else if Kind = value_int32 then
  begin
    IntValue := Buffer.GetInt32;
  end
  else if Kind = value_uint32 then
  begin
    DwordValue := Buffer.GetUInt32;
  end
  else if Kind = value_float64 then
  begin
    FloatValue := Buffer.GetDouble;
  end
  else if Kind = value_string then
  begin
    StringValue := Buffer.ReadWideString;
  end
  else if Kind = value_host_function then
  begin
  end
  else if Kind = value_library_function then
  begin
  end
  else if Kind = value_script_function then
  begin
  end
  else if Kind = value_class then
  begin
  end
  else if Kind = value_array then
  begin
    ArrayValue := TVarArrayEC.Create;
    ArrayValue.LoadFromBuffer(Buffer);
  end
  else if Kind = value_reference then
  begin
  end;
end;
{ @end $7A79C8 }

{ @routine $7A7AB8 TVarArrayEC_Create }
constructor TVarArrayEC.Create;
begin
  inherited Create;
end;
{ @end $7A7AB8 }

{ @routine $7A7AF0 TVarArrayEC_Destroy }
destructor TVarArrayEC.Destroy;
begin
  Clear;
  inherited Destroy;
end;
{ @end $7A7AF0 }

{ @routine $7A7B1C TVarArrayEC_ClearStorage }
procedure TVarArrayEC.ClearStorage;
begin
  if Data <> nil then
  begin
    HeapFree(GetProcessHeap, 0, Data);
    Data := nil;
  end;
  if NameOrder <> nil then
  begin
    HeapFree(GetProcessHeap, 0, NameOrder);
    NameOrder := nil;
  end;
  Count := 0;
end;
{ @end $7A7B1C }

{ @routine $7A7B60 TVarArrayEC_Clear }
procedure TVarArrayEC.Clear;
var
  i: Integer;
begin
  for i := 0 to Count - 1 do
  begin
    if (GetItem(i).Kind = value_array) and (GetItem(i).AsArray <> nil) then GetItem(i).AsArray.Clear;
    GetItem(i).Free;
  end;
  ClearStorage;
end;
{ @end $7A7B60 }

{ @routine $7A7BC4 TVarArrayEC_CopyFrom }
procedure TVarArrayEC.CopyFrom(Source: TVarArrayEC; CopyArrays: Boolean);
var
  Item, SourceItem: TVarEC;
  i: Integer;
begin
  Clear;
  Count := Source.Count;
  if Count < 1 then Exit;
  Data := HeapAlloc(GetProcessHeap, 0, Count * SizeOf(TVarEC));
  NameOrder := HeapAlloc(GetProcessHeap, 0, Count * SizeOf(Integer));
  CopyMemory(NameOrder, Source.NameOrder, Count * SizeOf(Integer));
  for i := 0 to Count - 1 do
  begin
    SourceItem := Source[i];
    Item := TVarEC.Create(value_empty);
    SetItem(i, Item);
    Item.Name := SourceItem.Name;
    Item.AssignFrom(SourceItem, CopyArrays);
  end;
end;
{ @end $7A7BC4 }

{ @routine $7A7C90 TVarArrayEC_FindNameOrderIndex }
function TVarArrayEC.FindNameOrderIndex(const Name: WideString): Integer;
var
  Low, High, Middle, Comparison: Integer;
  Item: TVarEC;
begin
  if Count < 1 then
  begin
    Result := -1;
    Exit;
  end;
  Low := 0;
  High := Count - 1;
  while True do
  begin
    Middle := (High - Low) div 2 + Low;
    Item := GetItemByNameOrder(Middle);
    Comparison := CompareScriptNames(PWideChar(Name), PWideChar(Item.Name));
    if Comparison = 0 then
    begin
      Result := Middle;
      Exit;
    end
    else if Comparison < 0 then High := Middle - 1
    else Low := Middle + 1;
    if High < Low then Break;
  end;
  Result := -1;
end;
{ @end $7A7C90 }

{ @routine $7A7D24 TVarArrayEC_FindNameInsertionIndex }
function TVarArrayEC.FindNameInsertionIndex(const Name: WideString): Integer;
var
  Low, High, Middle, Comparison: Integer;
  Item: TVarEC;
begin
  if Count <= 0 then
  begin
    Result := 0;
    Exit;
  end;
  Low := 0;
  High := Count - 1;
  while True do
  begin
    Middle := (High - Low) div 2 + Low;
    Item := GetItemByNameOrder(Middle);
    Comparison := CompareScriptNames(PWideChar(Name), PWideChar(Item.Name));
    if Comparison = 0 then
    begin
      Result := Middle;
      Exit;
    end;
    if Comparison < 0 then High := Middle - 1
    else Low := Middle + 1;
    if High < Low then Break;
  end;
  if Comparison < 0 then Result := Middle
  else Result := Middle + 1;
end;
{ @end $7A7D24 }

{ @routine $7A7DBC TVarArrayEC_SetNameOrderIndex }
procedure TVarArrayEC.SetNameOrderIndex(Index: Integer; DataIndex: Integer);
asm
  PUSH EAX
  PUSH EBX
  MOV EBX, Self
  MOV EAX, Index
  SHL EAX, 2
  ADD EAX, [EBX].TVarArrayEC.NameOrder
  MOV EBX, DataIndex
  MOV [EAX], EBX
  POP EBX
  POP EAX
end;
{ @end $7A7DBC }

{ @routine $7A7DD0 TVarArrayEC_GetNameOrderIndex }
function TVarArrayEC.GetNameOrderIndex(Index: Integer): Integer;
asm
  PUSH EBX
  MOV EBX, Self
  MOV EAX, Index
  SHL EAX, 2
  ADD EAX, [EBX].TVarArrayEC.NameOrder
  MOV EAX, [EAX]
  POP EBX
end;
{ @end $7A7DD0 }

{ @routine $7A7DE0 TVarArrayEC_GetItemByNameOrder }
function TVarArrayEC.GetItemByNameOrder(Index: Integer): TVarEC;
asm
  PUSH EBX
  MOV EBX, Self
  MOV EAX, Index
  SHL EAX, 2
  ADD EAX, [EBX].TVarArrayEC.NameOrder
  MOV EAX, [EAX]
  MOV EBX, [EBX].TVarArrayEC.Data
  MOV EAX, [EBX + EAX * 4]
  POP EBX
end;
{ @end $7A7DE0 }

{ @routine $7A7DF8 TVarArrayEC_FindNameOrderForDataIndex }
function TVarArrayEC.FindNameOrderForDataIndex(DataIndex: Integer): Integer;
asm
  PUSH EBX
  PUSH ECX
  PUSH EDX
  PUSH ESI
  MOV EBX, DataIndex
  MOV EAX, Self
  MOV ECX, [EAX].TVarArrayEC.Count
  XOR EDX, EDX
  MOV ESI, [EAX].TVarArrayEC.NameOrder
  MOV EAX, -1
  TEST ECX, ECX
  JZ @@Done
@@Next:
  MOV EAX, [ESI]
  CMP EAX, EBX
  JZ @@Found
  ADD ESI, 4
  INC EDX
  DEC ECX
  JNZ @@Next
  MOV EAX, -1
  JMP @@Done
@@Found:
  MOV EAX, EDX
@@Done:
  POP ESI
  POP EDX
  POP ECX
  POP EBX
end;
{ @end $7A7DF8 }

{ @routine $7A7E2C TVarArrayEC_GetItem }
function TVarArrayEC.GetItem(Index: Integer): TVarEC;
asm
  PUSH EBX
  MOV EBX, Self
  MOV EAX, Index
  SHL EAX, 2
  ADD EAX, [EBX].TVarArrayEC.Data
  MOV EAX, [EAX]
  POP EBX
end;
{ @end $7A7E2C }

{ @routine $7A7E3C TVarArrayEC_SetItem }
procedure TVarArrayEC.SetItem(Index: Integer; Value: TVarEC);
asm
  PUSH EAX
  PUSH EBX
  MOV EBX, Self
  MOV EAX, Index
  SHL EAX, 2
  ADD EAX, [EBX].TVarArrayEC.Data
  MOV EBX, Value
  MOV [EAX], EBX
  POP EBX
  POP EAX
end;
{ @end $7A7E3C }

{ @routine $7A7E50 TVarArrayEC_GetItemNE }
function TVarArrayEC.GetItemNE(Index: Integer): TVarEC;
begin
  if (Index < 0) or (Index >= Count) then Result := nil
  else Result := GetItem(Index);
end;
{ @end $7A7E50 }

{ @routine $7A7E64 TVarArrayEC_IndexOf }
function TVarArrayEC.IndexOf(Value: TVarEC): Integer;
asm
  PUSH ESI
  PUSH EDX
  PUSH ECX
  PUSH EBX
  MOV EBX, Value
  MOV EAX, Self
  MOV ECX, [EAX].TVarArrayEC.Count
  XOR EDX, EDX
  MOV ESI, [EAX].TVarArrayEC.Data
  MOV EAX, -1
  TEST ECX, ECX
  JZ @@Done
@@Next:
  MOV EAX, [ESI]
  CMP EAX, EBX
  JZ @@Found
  ADD ESI, 4
  INC EDX
  DEC ECX
  JNZ @@Next
  MOV EAX, -1
  JMP @@Done
@@Found:
  MOV EAX, EDX
@@Done:
  POP EBX
  POP ECX
  POP EDX
  POP ESI
end;
{ @end $7A7E64 }

{ @routine $7A7E98 TVarArrayEC_GetVar }
function TVarArrayEC.GetVar(const Name: WideString): TVarEC;
begin
  Result := GetVarNE(Name);
  if Result = nil then raise ExceptionExpressionEC.Create('Var not found:' + Name);
end;
{ @end $7A7E98 }

{ @routine $7A7F40 TVarArrayEC_GetVarNE }
function TVarArrayEC.GetVarNE(const Name: WideString): TVarEC;
var
  Low, High, Middle, Comparison: Integer;
  Item: TVarEC;
begin
  if Count < 1 then
  begin
    Result := nil;
    Exit;
  end;
  Low := 0;
  High := Count - 1;
  while True do
  begin
    Middle := (High - Low) div 2 + Low;
    Item := GetItemByNameOrder(Middle);
    Comparison := CompareScriptNames(PWideChar(Name), PWideChar(Item.Name));
    if Comparison = 0 then
    begin
      Result := GetItem(GetNameOrderIndex(Middle));
      Exit;
    end
    else if Comparison < 0 then High := Middle - 1
    else Low := Middle + 1;
    if High < Low then Break;
  end;
  Result := nil;
end;
{ @end $7A7F40 }

{ @routine $7A7FE4 TVarArrayEC_Delete }
procedure TVarArrayEC.Delete(Index: Integer);
var
  i, NameIndex, DataIndex: Integer;
  Item: TVarEC;
begin
  if Index < 0 then Exit;
  if Index >= Count then Exit;
  Item := GetItem(Index);
  if Item <> nil then Item.Free;
  NameIndex := FindNameOrderForDataIndex(Index);
  for i := NameIndex to Count - 2 do SetNameOrderIndex(i, GetNameOrderIndex(i + 1));
  for i := Index to Count - 2 do SetItem(i, GetItem(i + 1));
  Dec(Count);
  for i := 0 to Count - 1 do
  begin
    DataIndex := GetNameOrderIndex(i);
    if DataIndex > Index then SetNameOrderIndex(i, DataIndex - 1);
  end;
  if Count < 1 then Clear;
end;
{ @end $7A7FE4 }

{ @routine $7A80A4 TVarArrayEC_Remove }
procedure TVarArrayEC.Remove(Value: TVarEC);
begin
  Delete(IndexOf(Value));
end;
{ @end $7A80A4 }

{ @routine $7A80C0 TVarArrayEC_DeleteByName }
procedure TVarArrayEC.DeleteByName(const Name: WideString);
var
  Index, i, NameIndex, DataIndex: Integer;
  Item: TVarEC;
begin
  NameIndex := FindNameOrderIndex(Name);
  if NameIndex < 0 then Exit;
  Index := GetNameOrderIndex(NameIndex);
  Item := GetItem(Index);
  if Item <> nil then Item.Free;
  for i := NameIndex to Count - 2 do SetNameOrderIndex(i, GetNameOrderIndex(i + 1));
  for i := Index to Count - 2 do SetItem(i, GetItem(i + 1));
  Dec(Count);
  for i := 0 to Count - 1 do
  begin
    DataIndex := GetNameOrderIndex(i);
    if DataIndex > Index then SetNameOrderIndex(i, DataIndex - 1);
  end;
  if Count < 1 then Clear;
end;
{ @end $7A80C0 }

{ @routine $7A817C TVarArrayEC_AddItem }
procedure TVarArrayEC.AddItem(Value: TVarEC);
var
  i, InsertionIndex: Integer;
begin
  if Data = nil then Data := HeapAlloc(GetProcessHeap, 0, (Count + 1) * SizeOf(TVarEC))
  else Data := HeapReAlloc(GetProcessHeap, 0, Data, (Count + 1) * SizeOf(TVarEC));
  SetItem(Count, Value);
  InsertionIndex := FindNameInsertionIndex(Value.Name);
  if InsertionIndex >= Count then
  begin
    Inc(Count);
    if NameOrder = nil then NameOrder := HeapAlloc(GetProcessHeap, 0, Count * SizeOf(Integer))
    else NameOrder := HeapReAlloc(GetProcessHeap, 0, NameOrder, Count * SizeOf(Integer));
    SetNameOrderIndex(Count - 1, Count - 1);
  end
  else
  begin
    Inc(Count);
    NameOrder := HeapReAlloc(GetProcessHeap, 0, NameOrder, Count * SizeOf(Integer));
    for i := Count - 1 downto InsertionIndex + 1 do SetNameOrderIndex(i, GetNameOrderIndex(i - 1));
    SetNameOrderIndex(InsertionIndex, Count - 1);
  end;
end;
{ @end $7A817C }

{ @routine $7A8288 TVarArrayEC_Add }
function TVarArrayEC.Add(const Name: WideString; Kind: TScriptValueKind): TVarEC;
var
  Item: TVarEC;
begin
  Item := TVarEC.Create(Kind);
  Item.Name := Name;
  try
    AddItem(Item);
  except
    Item.Free;
    raise;
  end;
  Result := Item;
end;
{ @end $7A8288 }

{ @routine $7A82F4 TVarArrayEC_SaveToBuffer }
procedure TVarArrayEC.SaveToBuffer(Buffer: TBufEC);
var
  i: Integer;
begin
  Buffer.AddIntegerValue(Count);
  for i := 0 to Count - 1 do GetItem(i).SaveToBuffer(Buffer);
end;
{ @end $7A82F4 }

{ @routine $7A832C TVarArrayEC_LoadFromBuffer }
procedure TVarArrayEC.LoadFromBuffer(Buffer: TBufEC);
var
  ItemCount, i: Integer;
  Item: TVarEC;
begin
  Clear;
  ItemCount := Buffer.GetInt32;
  for i := 0 to ItemCount - 1 do
  begin
    Item := TVarEC.Create(value_empty);
    Item.LoadFromBuffer(Buffer);
    AddItem(Item);
  end;
end;
{ @end $7A832C }

{ @routine $7A8374 TVarArrayEC_AppendFromBuffer }
procedure TVarArrayEC.AppendFromBuffer(Buffer: TBufEC);
var
  ItemCount, i: Integer;
  Item: TVarEC;
begin
  ItemCount := Buffer.GetInt32;
  for i := 0 to ItemCount - 1 do
  begin
    Item := TVarEC.Create(value_empty);
    Item.LoadFromBuffer(Buffer);
    AddItem(Item);
  end;
end;
{ @end $7A8374 }

{ @routine $7A83B8 TCodeAnalyzerEC_Create }
constructor TCodeAnalyzerEC.Create;
begin
  inherited Create;
end;
{ @end $7A83B8 }

{ @routine $7A83F0 TCodeAnalyzerEC_Destroy }
destructor TCodeAnalyzerEC.Destroy;
begin
  Clear;
  inherited Destroy;
end;
{ @end $7A83F0 }

{ @routine $7A841C TCodeAnalyzerEC_Clear }
procedure TCodeAnalyzerEC.Clear;
var
  Token, Previous: TCodeAnalyzerUnitEC;
begin
  Token := First;
  while Token <> nil do
  begin
    Previous := Token;
    Token := Token.Next;
    Previous.Free;
  end;
  First := nil;
  Last := nil;
  Token := FirstFree;
  while Token <> nil do
  begin
    Previous := Token;
    Token := Token.Next;
    Previous.Free;
  end;
  FirstFree := nil;
  LastFree := nil;
end;
{ @end $7A841C }

{ @routine $7A8468 TCodeAnalyzerEC_ReserveTokens }
procedure TCodeAnalyzerEC.ReserveTokens(Count: Integer);
var
  Token: TCodeAnalyzerUnitEC;
  i: Integer;
begin
  for i := 0 to Count - 1 do
  begin
    Token := TCodeAnalyzerUnitEC.Create;
    if LastFree <> nil then LastFree.Next := Token;
    Token.Prev := LastFree;
    Token.Next := nil;
    LastFree := Token;
    if FirstFree = nil then FirstFree := Token;
  end;
end;
{ @end $7A8468 }

{ @routine $7A84A8 TCodeAnalyzerEC_AcquireToken }
function TCodeAnalyzerEC.AcquireToken: TCodeAnalyzerUnitEC;
var
  Token: TCodeAnalyzerUnitEC;
begin
  if FirstFree = nil then ReserveTokens(64);
  Token := LastFree;
  if Token.Prev <> nil then Token.Prev.Next := Token.Next;
  if Token.Next <> nil then Token.Next.Prev := Token.Prev;
  if LastFree = Token then LastFree := Token.Prev;
  if FirstFree = Token then FirstFree := Token.Next;
  Result := Token;
end;
{ @end $7A84A8 }

{ @routine $7A84F4 TCodeAnalyzerEC_RecycleToken }
procedure TCodeAnalyzerEC.RecycleToken(Token: TCodeAnalyzerUnitEC);
begin
  if LastFree <> nil then LastFree.Next := Token;
  Token.Prev := LastFree;
  Token.Next := nil;
  LastFree := Token;
  if FirstFree = nil then FirstFree := Token;
end;
{ @end $7A84F4 }

{ @routine $7A8518 TCodeAnalyzerEC_ClearTokens }
procedure TCodeAnalyzerEC.ClearTokens;
begin
  while First <> nil do DeleteToken(Last);
end;
{ @end $7A8518 }

{ @routine $7A8530 TCodeAnalyzerEC_AddToken }
function TCodeAnalyzerEC.AddToken: TCodeAnalyzerUnitEC;
var
  Token: TCodeAnalyzerUnitEC;
begin
  Token := AcquireToken;
  if Last <> nil then Last.Next := Token;
  Token.Prev := Last;
  Token.Next := nil;
  Last := Token;
  if First = nil then First := Token;
  Result := Token;
end;
{ @end $7A8530 }

{ @routine $7A8560 TCodeAnalyzerEC_DeleteToken }
procedure TCodeAnalyzerEC.DeleteToken(Token: TCodeAnalyzerUnitEC);
begin
  if Token.Prev <> nil then Token.Prev.Next := Token.Next;
  if Token.Next <> nil then Token.Next.Prev := Token.Prev;
  if Last = Token then Last := Token.Prev;
  if First = Token then First := Token.Next;
  RecycleToken(Token);
end;
{ @end $7A8560 }

{ @routine $7A8598 TCodeAnalyzerEC_AppendText }
procedure TCodeAnalyzerEC.AppendText(Text: WideString; SourceOffset, NewlineOffset: Integer);
var
  C: WideChar;
  Index: Integer;
  Token: TCodeAnalyzerUnitEC;
  TextLength, QuoteStart, RunStart, RunLength, HexValue, HexDigits: Integer;
begin
  TextLength := Length(Text);
  QuoteStart := -1;
  RunStart := -1;
  RunLength := 0;
  Index := 0;
  while Index < TextLength do
  begin
    C := Text[Index + 1];
    if QuoteStart = -1 then
    begin
      if (C = '(') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_open_paren;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = ')') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_close_paren;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '{') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_open_brace;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '}') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_close_brace;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '[') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_open_bracket;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = ']') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_close_bracket;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '/') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '*') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_block_comment_start;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '*') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '/') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_block_comment_end;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '/') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '/') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_line_comment;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '.') then
      begin
        // The native tokenizer counts a dot as two source characters.
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_dot;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
      end
      else if (C = '-') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '>') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_arrow;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '&') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '&') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_logical_and;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '|') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '|') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_logical_or;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '+') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_plus;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '-') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_minus;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '*') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_multiply;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '/') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_divide;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '%') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_modulo;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '&') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_bit_and;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '|') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_bit_or;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '^') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_bit_xor;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '~') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_bit_not;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '!') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '=') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_not_equal;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '!') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_logical_not;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '<') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '<') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_shift_left;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '>') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '>') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_shift_right;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '=') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '=') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_equal;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '=') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_assign;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '<') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '=') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_less_equal;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '>') and (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '=') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_greater_equal;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 2;
        Inc(Index);
      end
      else if (C = '<') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_less;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = '>') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_greater;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = ';') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_semicolon;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = ':') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_colon;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = ',') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_comma;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
      end
      else if (C = ' ') or (C = #9) then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        if (Last = nil) or ((Last <> nil) and (Last.TokenKind <> token_whitespace)) then
        begin
          Token := AddToken;
          Token.TokenKind := token_whitespace;
          Token.SourceStart := Index + SourceOffset;
          Token.SourceLength := 1;
        end
        else Inc(Last.SourceLength);
      end
      else if (C = #13) or (C = #10) then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        RunStart := -1;
        Token := AddToken;
        Token.TokenKind := token_newline;
        Token.SourceStart := Index + SourceOffset;
        Token.SourceLength := 1;
        Inc(SourceOffset, NewlineOffset);
        if (Index + 1 < TextLength) and ((Text[(Index + 1) + 1] = #13) or
          (Text[(Index + 1) + 1] = #10)) then
        begin
          Inc(Index);
          Inc(Token.SourceLength);
        end;
      end
      else if (C = '"') or (C = '''') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
          Inc(Last.SourceLength, RunLength);
        end;
        Token := AddToken;
        Token.TokenKind := token_string_literal;
        QuoteStart := Index;
        Last.SourceStart := Index + SourceOffset;
        Last.SourceLength := 2;
        Last.Text := '';
        RunStart := Index + 1;
        RunLength := 0;
      end
      else if C > ' ' then
      begin
        if (Last = nil) or (Last.TokenKind <> token_unquoted_text) then
        begin
          Token := AddToken;
          Token.TokenKind := token_unquoted_text;
          Last.SourceStart := Index + SourceOffset;
          Last.SourceLength := 0;
          Last.Text := '';
          RunStart := Index;
          RunLength := 1;
        end
        else Inc(RunLength);
      end;
    end
    else if Last.TokenKind = token_string_literal then
    begin
      Inc(RunLength);
      if C = '\' then
      begin
        if (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '\') then
        begin
          if (RunStart >= 0) and (RunLength > 0) then
          begin
            Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength - 1);
            Inc(Last.SourceLength, RunLength - 1);
          end;
          Last.Text := Last.Text + C;
          Inc(Last.SourceLength, 2);
          Inc(Index);
          RunStart := Index + 1;
          RunLength := 0;
        end
        else if (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '"') then
        begin
          if (RunStart >= 0) and (RunLength > 0) then
          begin
            Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength - 1);
            Inc(Last.SourceLength, RunLength - 1);
          end;
          Last.Text := Last.Text + '"';
          Inc(Last.SourceLength, 2);
          Inc(Index);
          RunStart := Index + 1;
          RunLength := 0;
        end
        else if (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = '''') then
        begin
          if (RunStart >= 0) and (RunLength > 0) then
          begin
            Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength - 1);
            Inc(Last.SourceLength, RunLength - 1);
          end;
          Last.Text := Last.Text + '''';
          Inc(Last.SourceLength, 2);
          Inc(Index);
          RunStart := Index + 1;
          RunLength := 0;
        end
        else if (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = 'n') then
        begin
          if (RunStart >= 0) and (RunLength > 0) then
          begin
            Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength - 1);
            Inc(Last.SourceLength, RunLength - 1);
          end;
          Last.Text := Last.Text + #13#10;
          Inc(Last.SourceLength, 2);
          Inc(Index);
          RunStart := Index + 1;
          RunLength := 0;
        end
        else if (Index + 1 < TextLength) and (Text[(Index + 1) + 1] = 'x') then
        begin
          if (RunStart >= 0) and (RunLength > 0) then
          begin
            Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength - 1);
            Inc(Last.SourceLength, RunLength - 1);
          end;
          Inc(Last.SourceLength, 2);
          Inc(Index, 2);
          HexValue := 0;
          HexDigits := 0;
          while (Index < TextLength) and (HexDigits < 4) do
          begin
            C := Text[Index + 1];
            if (C >= '0') and (C <= '9') then HexValue := HexValue * 16 + Ord(C) - Ord('0')
            else if (C >= 'a') and (C <= 'f') then HexValue := HexValue * 16 + Ord(C) - Ord('a') + 10
            else if (C >= 'A') and (C <= 'F') then HexValue := HexValue * 16 + Ord(C) - Ord('A') + 10
            else Break;
            Inc(HexDigits);
            Inc(Last.SourceLength);
            Inc(Index);
          end;
          Last.Text := Last.Text + WideChar(HexValue);
          Dec(Index);
          RunStart := Index + 1;
          RunLength := 0;
        end;
      end
      // Either quote closes the native string, regardless of its opener.
      else if (C = '"') or (C = '''') then
      begin
        if (RunStart >= 0) and (RunLength > 0) then
        begin
          Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength - 1);
          Inc(Last.SourceLength, RunLength - 1);
        end;
        RunStart := -1;
        QuoteStart := -1;
      end;
    end;
    Inc(Index);
  end;
  if (RunStart >= 0) and (RunLength > 0) then
    Last.Text := Last.Text + Copy(Text, RunStart + 1, RunLength);
end;
{ @end $7A8598 }

{ @routine $7A9CD4 TCodeAnalyzerEC_Tokenize }
procedure TCodeAnalyzerEC.Tokenize(Text: WideString; NewlineOffset: Integer);
begin
  ClearTokens;
  AppendText(Text, 0, NewlineOffset);
end;
{ @end $7A9CD4 }

{ @routine $7A9D58 TCodeAnalyzerEC_ValidateDelimiters }
function TCodeAnalyzerEC.ValidateDelimiters: WideString;
var
  Depth, OpenCount, CloseCount: Integer;
  Token: TCodeAnalyzerUnitEC;
  Stack: array of Byte;
begin
  Result := '';
  OpenCount := 0;
  CloseCount := 0;
  Token := First;
  while Token <> nil do
  begin
    if (Token.TokenKind = token_open_paren) or (Token.TokenKind = token_open_brace) or
      (Token.TokenKind = token_open_bracket) or (Token.TokenKind = token_block_comment_start) then Inc(OpenCount);
    if (Token.TokenKind = token_close_paren) or (Token.TokenKind = token_close_brace) or
      (Token.TokenKind = token_close_bracket) or (Token.TokenKind = token_block_comment_end) then Inc(CloseCount);
    Token := Token.Next;
  end;
  if OpenCount <> CloseCount then
  begin
    Result := FormatScriptError(0, Last.SourceStart + Last.SourceLength);
    Exit;
  end;
  if OpenCount < 1 then Exit;
  SetLength(Stack, OpenCount);
  try
    Depth := 0;
    Token := First;
    while Token <> nil do
    begin
      if Token.TokenKind = token_open_paren then
      begin
        Stack[Depth] := 1;
        Inc(Depth);
      end
      else if Token.TokenKind = token_open_brace then
      begin
        Stack[Depth] := 2;
        Inc(Depth);
      end
      else if Token.TokenKind = token_open_bracket then
      begin
        Stack[Depth] := 3;
        Inc(Depth);
      end
      else if Token.TokenKind = token_block_comment_start then
      begin
        Stack[Depth] := 4;
        Inc(Depth);
      end
      else if Token.TokenKind = token_close_paren then
      begin
        // Native checks total openings here, not the current stack depth.
        if (OpenCount < 1) or (Stack[Depth - 1] <> 1) then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Stack := nil;
          Exit;
        end;
        Dec(Depth);
      end
      else if Token.TokenKind = token_close_brace then
      begin
        if (OpenCount < 1) or (Stack[Depth - 1] <> 2) then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Stack := nil;
          Exit;
        end;
        Dec(Depth);
      end
      else if Token.TokenKind = token_close_bracket then
      begin
        if (OpenCount < 1) or (Stack[Depth - 1] <> 3) then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Stack := nil;
          Exit;
        end;
        Dec(Depth);
      end
      else if Token.TokenKind = token_block_comment_end then
      begin
        if (OpenCount < 1) or (Stack[Depth - 1] <> 4) then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Stack := nil;
          Exit;
        end;
        Dec(Depth);
      end;
      Token := Token.Next;
    end;
    if Depth > 0 then
    begin
      Result := FormatScriptError(0, Last.SourceStart + Last.SourceLength);
      Stack := nil;
      Exit;
    end;
  except
    Stack := nil;
    raise;
  end;
  Stack := nil;
end;
{ @end $7A9D58 }

{ @routine $7AA018 TCodeAnalyzerEC_RemoveWhitespace }
procedure TCodeAnalyzerEC.RemoveWhitespace;
var
  Token, Previous: TCodeAnalyzerUnitEC;
begin
  Token := First;
  while Token <> nil do
  begin
    Previous := Token;
    Token := Token.Next;
    if Previous.TokenKind = token_whitespace then DeleteToken(Previous);
  end;
end;
{ @end $7AA018 }

{ @routine $7AA040 TCodeAnalyzerEC_RemoveNewlines }
procedure TCodeAnalyzerEC.RemoveNewlines;
var
  Token, Previous: TCodeAnalyzerUnitEC;
begin
  Token := First;
  while Token <> nil do
  begin
    Previous := Token;
    Token := Token.Next;
    if Previous.TokenKind = token_newline then DeleteToken(Previous);
  end;
end;
{ @end $7AA040 }

{ @routine $7AA068 TCodeAnalyzerEC_RemoveComments }
procedure TCodeAnalyzerEC.RemoveComments;
var
  Token, Previous: TCodeAnalyzerUnitEC;
  LineComment: Boolean;
  CommentDepth: Integer;
begin
  LineComment := False;
  CommentDepth := 0;
  Token := First;
  while Token <> nil do
  begin
    Previous := Token;
    Token := Token.Next;
    if not LineComment and (CommentDepth = 0) then
    begin
      if Previous.TokenKind = token_block_comment_start then
      begin
        CommentDepth := 1;
        DeleteToken(Previous);
      end
      else if Previous.TokenKind = token_line_comment then
      begin
        LineComment := True;
        DeleteToken(Previous);
      end;
    end
    else
    begin
      if (CommentDepth <> 0) and (Previous.TokenKind = token_block_comment_start) then Inc(CommentDepth)
      else if LineComment and (Previous.TokenKind = token_newline) then LineComment := False
      else if (CommentDepth <> 0) and (Previous.TokenKind = token_block_comment_end) then Dec(CommentDepth);
      DeleteToken(Previous);
    end;
  end;
end;
{ @end $7AA068 }

{ @routine $7AA0F0 TExpressionInstrEC_Destroy }
destructor TExpressionInstrEC.Destroy;
begin
  Operands := nil;
  inherited Destroy;
end;
{ @end $7AA0F0 }

{ @routine $7AA124 InitInstr }
procedure InitInstr(Instruction: TExpressionInstrEC; Token: TCodeTokenKind);
begin
  if Token = token_plus then Instruction.Opcode := expr_op_add
  else if Token = token_minus then Instruction.Opcode := expr_op_subtract
  else if Token = token_multiply then Instruction.Opcode := expr_op_multiply
  else if Token = token_divide then Instruction.Opcode := expr_op_divide
  else if Token = token_modulo then Instruction.Opcode := expr_op_modulo
  else if Token = token_bit_and then Instruction.Opcode := expr_op_bit_and
  else if Token = token_bit_or then Instruction.Opcode := expr_op_bit_or
  else if Token = token_bit_xor then Instruction.Opcode := expr_op_bit_xor
  else if Token = token_bit_not then Instruction.Opcode := expr_op_bit_not
  else if Token = token_logical_and then Instruction.Opcode := expr_op_logical_and
  else if Token = token_logical_or then Instruction.Opcode := expr_op_logical_or
  else if Token = token_logical_not then Instruction.Opcode := expr_op_logical_not
  else if Token = token_shift_left then Instruction.Opcode := expr_op_shift_left
  else if Token = token_shift_right then Instruction.Opcode := expr_op_shift_right
  else if Token = token_equal then Instruction.Opcode := expr_op_equal
  else if Token = token_not_equal then Instruction.Opcode := expr_op_not_equal
  else if Token = token_less then Instruction.Opcode := expr_op_less
  else if Token = token_greater then Instruction.Opcode := expr_op_greater
  else if Token = token_less_equal then Instruction.Opcode := expr_op_less_equal
  else if Token = token_greater_equal then Instruction.Opcode := expr_op_greater_equal
  else raise ExceptionExpressionEC.Create('InitInstr');
end;
{ @end $7AA124 }

{ @routine $7AA248 TExpressionInstrEC_CopyFrom }
procedure TExpressionInstrEC.CopyFrom(Source: TExpressionInstrEC);
var
  i: Integer;
begin
  Opcode := Source.Opcode;
  OperandCount := Source.OperandCount;
  Operands := nil;
  if Source.Operands <> nil then
  begin
    SetLength(Operands, OperandCount);
    for i := 0 to OperandCount - 1 do Operands[i] := Source.Operands[i];
  end;
end;
{ @end $7AA248 }

{ @routine $7AA2AC TExpressionVarEC_Destroy }
destructor TExpressionVarEC.Destroy;
begin
  if Kind = expr_var_owned_value then Value.Free;
  Value := nil;
  MemberPath := nil;
  inherited Destroy;
end;
{ @end $7AA2AC }

{ @routine $7AA2F4 TExpressionVarEC_CopyFrom }
procedure TExpressionVarEC.CopyFrom(Source: TExpressionVarEC);
var
  i, Count: Integer;
begin
  Name := Source.Name;
  Kind := Source.Kind;
  Value := nil;
  if Kind = expr_var_named_value then Value := Source.Value
  else if (Kind = expr_var_owned_value) and (Source.Value <> nil) then
  begin
    Value := TVarEC.Create(value_empty);
    Value.AssignFrom(Source.Value, False);
  end;
  if Source.MemberPath <> nil then
  begin
    Count := High(Source.MemberPath) + 1;
    SetLength(MemberPath, Count);
    for i := 0 to Count - 1 do MemberPath[i] := Source.MemberPath[i];
  end;
end;
{ @end $7AA2F4 }

{ @routine $7AA398 TExpressionVarEC_SplitMemberPath }
function TExpressionVarEC.SplitMemberPath: Boolean;
var
  Start, Stop, Count, i, Parts: Integer;
  Text: WideString;
begin
  Result := True;
  Text := Name;
  Count := Length(Text);
  Start := 0;
  Stop := Start;
  while Stop < Count do
  begin
    if Text[Stop + 1] = '.' then Break;
    Inc(Stop);
  end;
  if Stop >= Count then Exit;
  Name := Copy(Text, Start + 1, Stop - Start);
  Parts := 1;
  for i := Stop + 1 to Count - 1 do
    if Text[i + 1] = '.' then Inc(Parts);
  SetLength(MemberPath, Parts);
  i := 0;
  while Stop + 1 < Count do
  begin
    Start := Stop + 1;
    Stop := Start;
    while Stop < Count do
    begin
      if Text[Stop + 1] = '.' then Break;
      Inc(Stop);
    end;
    MemberPath[i] := Copy(Text, Start + 1, Stop - Start);
    Inc(i);
  end;
  Result := True;
end;
{ @end $7AA398 }

{ @routine $7AA4BC TExpressionVarEC_GetFullName }
function TExpressionVarEC.GetFullName: WideString;
var
  i: Integer;
begin
  Result := Name;
  if MemberPath <> nil then
    for i := 0 to High(MemberPath) do Result := Result + '.' + MemberPath[i];
end;
{ @end $7AA4BC }

{ @routine $7AA510 TExpressionVarEC_Resolve }
function TExpressionVarEC.Resolve(InitialKind: TScriptValueKind): TVarEC;
var
  i: Integer;
begin
  if Value <> nil then
  begin
    if MemberPath = nil then Result := Value
    else
    begin
      Result := Value;
      i := 0;
      while i <= High(MemberPath) do
      begin
        if Result.ValueKind = value_class then Result := Result.AsClass.FindVar(MemberPath[i])
        else if Result.ValueKind = value_script_function then Result := Result.AsFunction.FindVar(MemberPath[i])
        else raise ExceptionExpressionEC.Create('Not link var :' + GetFullName);
        if Result = nil then raise ExceptionExpressionEC.Create('Not link var :' + GetFullName);
        Inc(i);
      end;
    end;
  end
  else
  begin
    if Kind = expr_var_owned_value then Value := TVarEC.Create(InitialKind)
    else raise ExceptionExpressionEC.Create('Not link var :' + GetFullName);
    Result := Value;
  end;
end;
{ @end $7AA510 }

{ @routine $7AA6FC TExpressionEC_Create }
constructor TExpressionEC.Create;
begin
  inherited Create;
end;
{ @end $7AA6FC }

{ @routine $7AA734 TExpressionEC_Destroy }
destructor TExpressionEC.Destroy;
begin
  Clear;
  inherited Destroy;
end;
{ @end $7AA734 }

{ @routine $7AA760 TExpressionEC_Clear }
procedure TExpressionEC.Clear;
begin
  while VariableCount > 0 do DeleteVariable(VariableCount - 1);
  if not SharedInstructions then
    while InstructionCount > 0 do DeleteInstruction(InstructionCount - 1);
  ResultIndex := -1;
  SharedInstructions := False;
end;
{ @end $7AA760 }

{ @routine $7AA7A0 TExpressionEC_CopyFrom }
procedure TExpressionEC.CopyFrom(Source: TExpressionEC);
var
  i: Integer;
begin
  Clear;
  for i := 0 to Source.VariableCount - 1 do GetVariable(AddVariable).CopyFrom(Source.GetVariable(i));
  for i := 0 to Source.InstructionCount - 1 do GetInstruction(AddInstruction).CopyFrom(Source.GetInstruction(i));
  ResultIndex := Source.ResultIndex;
end;
{ @end $7AA7A0 }

{ @routine $7AA81C TExpressionEC_CopyFromFast }
procedure TExpressionEC.CopyFromFast(Source: TExpressionEC);
var
  i: Integer;
begin
  Clear;
  for i := 0 to Source.VariableCount - 1 do GetVariable(AddVariable).CopyFrom(Source.GetVariable(i));
  InstructionCount := Source.InstructionCount;
  Instructions := Source.Instructions;
  SharedInstructions := True;
  ResultIndex := Source.ResultIndex;
end;
{ @end $7AA81C }

{ @routine $7AA878 TExpressionEC_AddVariable }
function TExpressionEC.AddVariable: Integer;
begin
  Inc(VariableCount);
  if Variables = nil then Variables := HeapAlloc(GetProcessHeap, 0, VariableCount * SizeOf(TExpressionVarEC))
  else Variables := HeapReAlloc(GetProcessHeap, 0, Variables, VariableCount * SizeOf(TExpressionVarEC));
  SetVariable(VariableCount - 1, TExpressionVarEC.Create);
  Result := VariableCount - 1;
end;
{ @end $7AA878 }

{ @routine $7AA8DC TExpressionEC_DeleteVariable }
procedure TExpressionEC.DeleteVariable(Index: Integer);
var
  i: Integer;
begin
  if (Index < 0) or (Index >= VariableCount) then Exit;
  GetVariable(Index).Free;
  for i := Index to VariableCount - 2 do SetVariable(i, GetVariable(i + 1));
  Dec(VariableCount);
  if VariableCount <= 0 then
  begin
    HeapFree(GetProcessHeap, 0, Variables);
    Variables := nil;
  end;
end;
{ @end $7AA8DC }

{ @routine $7AA948 TExpressionEC_GetVariable }
function TExpressionEC.GetVariable(Index: Integer): TExpressionVarEC; cdecl;
asm
  PUSH EBX
  MOV EBX, Self
  MOV EAX, Index
  SHL EAX, 2
  ADD EAX, [EBX].TExpressionEC.Variables
  MOV EAX, [EAX]
  POP EBX
end;
{ @end $7AA948 }

{ @routine $7AA960 TExpressionEC_SetVariable }
procedure TExpressionEC.SetVariable(Index: Integer; Value: TExpressionVarEC); cdecl;
asm
  PUSH EAX
  PUSH EBX
  MOV EBX, Self
  MOV EAX, Index
  SHL EAX, 2
  ADD EAX, [EBX].TExpressionEC.Variables
  MOV EBX, Value
  MOV [EAX], EBX
  POP EBX
  POP EAX
end;
{ @end $7AA960 }

{ @routine $7AA97C TExpressionEC_AddInstruction }
function TExpressionEC.AddInstruction: Integer;
begin
  Inc(InstructionCount);
  if Instructions = nil then Instructions := HeapAlloc(GetProcessHeap, 0, InstructionCount * SizeOf(TExpressionInstrEC))
  else Instructions := HeapReAlloc(GetProcessHeap, 0, Instructions, InstructionCount * SizeOf(TExpressionInstrEC));
  SetInstruction(InstructionCount - 1, TExpressionInstrEC.Create);
  Result := InstructionCount - 1;
end;
{ @end $7AA97C }

{ @routine $7AA9E0 TExpressionEC_DeleteInstruction }
procedure TExpressionEC.DeleteInstruction(Index: Integer);
var
  i: Integer;
begin
  if (Index < 0) or (Index >= InstructionCount) then Exit;
  GetInstruction(Index).Free;
  for i := Index to InstructionCount - 2 do SetInstruction(i, GetInstruction(i + 1));
  Dec(InstructionCount);
  if InstructionCount <= 0 then
  begin
    HeapFree(GetProcessHeap, 0, Instructions);
    Instructions := nil;
  end;
end;
{ @end $7AA9E0 }

{ @routine $7AAA4C TExpressionEC_GetInstruction }
function TExpressionEC.GetInstruction(Index: Integer): TExpressionInstrEC; cdecl;
asm
  PUSH EBX
  MOV EBX, Self
  MOV EAX, Index
  SHL EAX, 2
  ADD EAX, [EBX].TExpressionEC.Instructions
  MOV EAX, [EAX]
  POP EBX
end;
{ @end $7AAA4C }

{ @routine $7AAA64 TExpressionEC_SetInstruction }
procedure TExpressionEC.SetInstruction(Index: Integer; Value: TExpressionInstrEC); cdecl;
asm
  PUSH EAX
  PUSH EBX
  MOV EBX, Self
  MOV EAX, Index
  SHL EAX, 2
  ADD EAX, [EBX].TExpressionEC.Instructions
  MOV EBX, Value
  MOV [EAX], EBX
  POP EBX
  POP EAX
end;
{ @end $7AAA64 }

{ @routine $7AAA80 TExpressionEC_Compile }
function TExpressionEC.Compile(Analyzer: TCodeAnalyzerEC; FirstToken, EndToken: TCodeAnalyzerUnitEC; NextToken: PCodeAnalyzerUnitEC): WideString;
var
  Token, Next: TCodeAnalyzerUnitEC;
  Compiler: TCompilerEC;
  Item, Reduced, Closing: TCompilerUnitEC;
  ResultSlot, Depth, ArgumentCount, OperandIndex: Integer;
  Slot: TExpressionVarEC;
  Instruction: TExpressionInstrEC;
  IntValue: Integer;
  DwordValue: Dword;
  FloatValue: Double;
  Text: WideString;
begin
  Clear;
  Result := '';
  if FirstToken = nil then FirstToken := Analyzer.First;
  if FirstToken = nil then
  begin
    Result := FormatScriptError(0, 0);
    Exit;
  end;
  Compiler := TCompilerEC.Create;
  Depth := 0;
  Token := FirstToken;
  while Token <> EndToken do
  begin
    if (Token.TokenKind <> token_block_comment_start) and (Token.TokenKind <> token_line_comment) then
    begin
      if Token.TokenKind = token_string_literal then
      begin
        Item := Compiler.AddUnit;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.SourceLength;
        Item.Kind := term_string_literal;
        Item.Text := Token.Text;
      end
      else if Token.TokenKind = token_comma then
      begin
        if Depth <= 0 then Break;
        Item := Compiler.AddUnit;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.SourceLength;
        Item.Kind := term_comma;
      end
      else if Token.TokenKind = token_assign then
      begin
        Item := Compiler.AddUnit;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.SourceLength;
        Item.Kind := term_assignment;
      end
      else if Token.TokenKind = token_open_paren then
      begin
        Item := Compiler.AddUnit;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.SourceLength;
        Item.Kind := term_open_paren;
        Inc(Depth);
      end
      else if Token.TokenKind = token_close_paren then
      begin
        Dec(Depth);
        if Depth < 0 then Break;
        Item := Compiler.AddUnit;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.SourceLength;
        Item.Kind := term_close_paren;
      end
      else if Token.TokenKind = token_open_bracket then
      begin
        Item := Compiler.AddUnit;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.SourceLength;
        Item.Kind := term_open_bracket;
        Inc(Depth);
      end
      else if Token.TokenKind = token_close_bracket then
      begin
        Dec(Depth);
        if Depth < 0 then Break;
        Item := Compiler.AddUnit;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.SourceLength;
        Item.Kind := term_close_bracket;
      end
      else if Token.TokenKind = token_assign then
      begin
        Item := Compiler.AddUnit;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.SourceLength;
        Item.Kind := term_assignment;
      end
      else if (Token.TokenKind = token_bit_not) or (Token.TokenKind = token_logical_not) then
      begin
        Item := Compiler.AddUnit;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.SourceLength;
        Item.Kind := term_unary_operator;
        Item.OperatorToken := Token.TokenKind;
      end
      // The original binary tests token_minus twice in this condition.
      else if (Token.TokenKind = token_plus) or (Token.TokenKind = token_minus) or (Token.TokenKind = token_multiply)
        or (Token.TokenKind = token_divide) or (Token.TokenKind = token_modulo) or (Token.TokenKind = token_minus)
        or (Token.TokenKind = token_bit_and) or (Token.TokenKind = token_bit_or) or (Token.TokenKind = token_bit_xor)
        or (Token.TokenKind = token_logical_and) or (Token.TokenKind = token_logical_or) or (Token.TokenKind = token_shift_left)
        or (Token.TokenKind = token_shift_right) or (Token.TokenKind = token_equal) or (Token.TokenKind = token_not_equal)
        or (Token.TokenKind = token_less) or (Token.TokenKind = token_greater) or (Token.TokenKind = token_less_equal)
        or (Token.TokenKind = token_greater_equal) then
      begin
        Item := Compiler.AddUnit;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.SourceLength;
        Item.Kind := term_binary_operator;
        Item.OperatorToken := Token.TokenKind;
      end
      else if Token.TokenKind = token_unquoted_text then
      begin
        Next := Token;
        if TryReadFloatLiteral(Next, FloatValue) then
        begin
          Item := Compiler.AddUnit;
          Item.SourceStart := Token.SourceStart;
          if Next = nil then Item.SourceLength := Analyzer.Last.SourceStart + Analyzer.Last.SourceLength - Token.SourceStart
          else Item.SourceLength := Next.Prev.SourceStart + Next.Prev.SourceLength - Token.SourceStart;
          Item.Kind := term_float_literal;
          Item.FloatValue := FloatValue;
          Token := Next;
          Continue;
        end
        else if TryReadDwordLiteral(Next, DwordValue) then
        begin
          Item := Compiler.AddUnit;
          Item.SourceStart := Token.SourceStart;
          if Next = nil then Item.SourceLength := Analyzer.Last.SourceStart + Analyzer.Last.SourceLength - Token.SourceStart
          else Item.SourceLength := Next.Prev.SourceStart + Next.Prev.SourceLength - Token.SourceStart;
          Item.Kind := term_uint_literal;
          Item.DwordValue := DwordValue;
          Token := Next;
          Continue;
        end
        else if TryReadIntegerLiteral(Next, IntValue) then
        begin
          Item := Compiler.AddUnit;
          Item.SourceStart := Token.SourceStart;
          if Next = nil then Item.SourceLength := Analyzer.Last.SourceStart + Analyzer.Last.SourceLength - Token.SourceStart
          else Item.SourceLength := Next.Prev.SourceStart + Next.Prev.SourceLength - Token.SourceStart;
          Item.Kind := term_int_literal;
          Item.IntValue := IntValue;
          Token := Next;
          Continue;
        end
        else if TryReadStringLiteral(Next, Text) then
        begin
          Item := Compiler.AddUnit;
          Item.SourceStart := Token.SourceStart;
          if Next = nil then Item.SourceLength := Analyzer.Last.SourceStart + Analyzer.Last.SourceLength - Token.SourceStart
          else Item.SourceLength := Next.Prev.SourceStart + Next.Prev.SourceLength - Token.SourceStart;
          Item.Kind := term_string_literal;
          Item.Text := Text;
          Token := Next;
          Continue;
        end
        else if TryReadMemberName(Next, Text) then
        begin
          Item := Compiler.AddUnit;
          Item.SourceStart := Token.SourceStart;
          if Next = nil then Item.SourceLength := Analyzer.Last.SourceStart + Analyzer.Last.SourceLength - Token.SourceStart
          else Item.SourceLength := Next.Prev.SourceStart + Next.Prev.SourceLength - Token.SourceStart;
          Item.Kind := term_name_path;
          Item.Text := Text;
          Token := Next;
          Continue;
        end
        else
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Compiler.Free;
          Exit;
        end;
      end
      else
      begin
        if Token.TokenKind = token_semicolon then Break;
        if (Token.TokenKind <> token_newline) and (Token.TokenKind <> token_whitespace) then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Compiler.Free;
          Exit;
        end;
      end;
    end;
    Token := Token.Next;
  end;
  if NextToken <> nil then NextToken^ := Token;
  Depth := 0;
  Item := Compiler.First;
  while Item <> nil do
  begin
    if (Item.Kind = term_open_paren) and (Item.Prev <> nil) and (Item.Prev.Kind = term_name_path) then
    begin
      Item.Kind := term_function_call;
      Item.Text := Item.Prev.Text;
      Compiler.DeleteUnit(Item.Prev);
      Inc(Depth);
    end
    else if Item.Kind = term_open_bracket then
    begin
      if (Item.Prev <> nil) and (Item.Prev.Kind = term_name_path) then
      begin
        Item.Kind := term_array_access;
        Item.Text := Item.Prev.Text;
        Compiler.DeleteUnit(Item.Prev);
        Inc(Depth);
      end
      else
      begin
        Result := FormatScriptError(0, Item.SourceStart);
        Compiler.Free;
        Exit;
      end;
    end
    else if Item.Kind = term_open_paren then Inc(Depth)
    else if Item.Kind = term_close_paren then Dec(Depth)
    else if Item.Kind = term_close_bracket then Dec(Depth);
    Item := Item.Next;
  end;
  if Depth <> 0 then
  begin
    if Token = nil then Token := Analyzer.Last;
    Result := FormatScriptError(0, Token.SourceStart + Token.SourceLength);
    Compiler.Free;
    Exit;
  end;
  Item := Compiler.First;
  while Item <> nil do
  begin
    if (Item.Kind = term_binary_operator) and (Item.OperatorToken = token_minus) and
      (Item.Next <> nil) and ((Item.Next.Kind = term_int_literal) or (Item.Next.Kind = term_float_literal)) then
    begin
      if (Item.Prev = nil) or ((Item.Prev.Kind <> term_int_literal) and (Item.Prev.Kind <> term_uint_literal) and
        (Item.Prev.Kind <> term_float_literal) and (Item.Prev.Kind <> term_close_paren) and
        (Item.Prev.Kind <> term_close_bracket) and (Item.Prev.Kind <> term_name_path)) then
      begin
        Item := Item.Next;
        Compiler.DeleteUnit(Item.Prev);
        Item.IntValue := -Item.IntValue;
        Item.FloatValue := -Item.FloatValue;
      end;
    end
    else if (Item.Kind = term_binary_operator) and (Item.OperatorToken = token_minus) and
      (Item.Next <> nil) and ((Item.Next.Kind = term_int_literal) or (Item.Next.Kind = term_uint_literal) or
      (Item.Next.Kind = term_float_literal) or (Item.Next.Kind = term_open_paren) or (Item.Next.Kind = term_function_call) or
      (Item.Next.Kind = term_array_access) or (Item.Next.Kind = term_name_path)) then
    begin
      if (Item.Prev = nil) or ((Item.Prev.Kind <> term_int_literal) and (Item.Prev.Kind <> term_uint_literal) and
        (Item.Prev.Kind <> term_float_literal) and (Item.Prev.Kind <> term_close_paren) and
        (Item.Prev.Kind <> term_close_bracket) and (Item.Prev.Kind <> term_name_path)) then Item.Kind := term_unary_operator;
    end;
    Item := Item.Next;
  end;
  Item := Compiler.First;
  while Item <> nil do
  begin
    if Item.Kind = term_binary_operator then
    begin
      if (Item.Prev = nil) or (Item.Next = nil) or
        not ((Item.Prev.Kind = term_name_path) or (Item.Prev.Kind = term_int_literal) or (Item.Prev.Kind = term_uint_literal)
          or (Item.Prev.Kind = term_float_literal) or (Item.Prev.Kind = term_string_literal)
          or (Item.Prev.Kind = term_close_paren) or (Item.Prev.Kind = term_close_bracket)) or
        not ((Item.Next.Kind = term_name_path) or (Item.Next.Kind = term_int_literal) or (Item.Next.Kind = term_uint_literal)
          or (Item.Next.Kind = term_float_literal) or (Item.Next.Kind = term_string_literal) or (Item.Next.Kind = term_open_paren)
          or (Item.Next.Kind = term_function_call) or (Item.Next.Kind = term_array_access) or (Item.Next.Kind = term_unary_operator)) then
      begin
        Result := FormatScriptError(0, Item.SourceStart);
        Compiler.Free;
        Exit;
      end;
    end
    else if Item.Kind = term_assignment then
    begin
      if (Item.Prev = nil) or (Item.Next = nil) or
        not ((Item.Prev.Kind = term_name_path) or (Item.Prev.Kind = term_close_bracket)) or
        not ((Item.Next.Kind = term_name_path) or (Item.Next.Kind = term_int_literal) or (Item.Next.Kind = term_uint_literal)
          or (Item.Next.Kind = term_float_literal) or (Item.Next.Kind = term_string_literal) or (Item.Next.Kind = term_open_paren)
          or (Item.Next.Kind = term_function_call) or (Item.Next.Kind = term_array_access) or (Item.Next.Kind = term_unary_operator)) then
      begin
        Result := FormatScriptError(0, Item.SourceStart);
        Compiler.Free;
        Exit;
      end;
    end
    else if (Item.Kind = term_unary_operator) and ((Item.Next = nil) or
      not ((Item.Next.Kind = term_name_path) or (Item.Next.Kind = term_int_literal) or (Item.Next.Kind = term_uint_literal)
        or (Item.Next.Kind = term_float_literal) or (Item.Next.Kind = term_string_literal) or (Item.Next.Kind = term_open_paren)
        or (Item.Next.Kind = term_function_call) or (Item.Next.Kind = term_array_access) or (Item.Next.Kind = term_unary_operator))) then
    begin
      Result := FormatScriptError(0, Item.SourceStart);
      Compiler.Free;
      Exit;
    end;
    Item := Item.Next;
  end;
  Item := Compiler.First;
  while Item <> nil do
  begin
    if Item.Kind = term_int_literal then
    begin
      Item.Kind := term_value_slot;
      Item.VariableIndex := AddVariable;
      Slot := GetVariable(Item.VariableIndex);
      Slot.Kind := expr_var_owned_value;
      Slot.Value := TVarEC.Create(value_int32);
      Slot.Value.AsInteger := Item.IntValue;
    end
    else if Item.Kind = term_uint_literal then
    begin
      Item.Kind := term_value_slot;
      Item.VariableIndex := AddVariable;
      Slot := GetVariable(Item.VariableIndex);
      Slot.Kind := expr_var_owned_value;
      Slot.Value := TVarEC.Create(value_uint32);
      Slot.Value.AsDword := Item.DwordValue;
    end
    else if Item.Kind = term_float_literal then
    begin
      Item.Kind := term_value_slot;
      Item.VariableIndex := AddVariable;
      Slot := GetVariable(Item.VariableIndex);
      Slot.Kind := expr_var_owned_value;
      Slot.Value := TVarEC.Create(value_float64);
      Slot.Value.AsFloat := Item.FloatValue;
    end
    else if Item.Kind = term_string_literal then
    begin
      Item.Kind := term_value_slot;
      Item.VariableIndex := AddVariable;
      Slot := GetVariable(Item.VariableIndex);
      Slot.Kind := expr_var_owned_value;
      Slot.Value := TVarEC.Create(value_string);
      Slot.Value.AsString := Item.Text;
    end
    else if Item.Kind = term_name_path then
    begin
      Item.Kind := term_value_slot;
      Item.VariableIndex := AddVariable;
      Slot := GetVariable(Item.VariableIndex);
      Slot.Kind := expr_var_named_value;
      Slot.Name := Item.Text;
      if not Slot.SplitMemberPath then
      begin
        Result := FormatScriptError(0, Item.SourceStart);
        Compiler.Free;
        Exit;
      end;
    end
    else if Item.Kind = term_function_call then
    begin
      Item.VariableIndex := AddVariable;
      Slot := GetVariable(Item.VariableIndex);
      Slot.Kind := expr_var_named_value;
      Slot.Name := Item.Text;
      if not Slot.SplitMemberPath then
      begin
        Result := FormatScriptError(0, Item.SourceStart);
        Compiler.Free;
        Exit;
      end;
    end
    else if Item.Kind = term_array_access then
    begin
      Item.VariableIndex := AddVariable;
      Slot := GetVariable(Item.VariableIndex);
      Slot.Kind := expr_var_named_value;
      Slot.Name := Item.Text;
      if not Slot.SplitMemberPath then
      begin
        Result := FormatScriptError(0, Item.SourceStart);
        Compiler.Free;
        Exit;
      end;
    end;
    Item := Item.Next;
  end;
  if Compiler.First = nil then
  begin
    Result := FormatScriptError(0, 0);
    Compiler.Free;
    Exit;
  end;
  while Compiler.First.Next <> nil do
  begin
    Item := Compiler.FindReducibleIndex;
    if Item = nil then Item := Compiler.FindReducibleCall;
    if Item = nil then Item := Compiler.FindReducibleOperator;
    if Item = nil then
    begin
      Clear;
      if Compiler.First = nil then Result := 'Unknown error'
      else Result := FormatScriptError(0, Compiler.First.SourceStart);
      Compiler.Free;
      Exit;
      // Unreachable raise.
      raise ExceptionExpressionEC.Create('Unknown error');
    end;
    if (Item.Kind = term_function_call) or (Item.Kind = term_array_access) then
    begin
      ArgumentCount := 0;
      Closing := Item.Next;
      while Closing <> nil do
      begin
        if Closing.Kind = term_value_slot then Inc(ArgumentCount)
        else if (Closing.Kind = term_close_paren) or (Closing.Kind = term_close_bracket) then Break;
        Closing := Closing.Next;
      end;
      if (Item.Kind = term_array_access) and (ArgumentCount < 1) then
      begin
        Clear;
        Result := FormatScriptError(0, Item.SourceStart);
        Compiler.Free;
        Exit;
        // Unreachable raise.
        raise ExceptionExpressionEC.Create('Unknown error');
      end;
      ResultSlot := AddVariable;
      if Item.Kind = term_function_call then GetVariable(ResultSlot).Kind := expr_var_owned_value
      else GetVariable(ResultSlot).Kind := expr_var_array_element;
      Instruction := GetInstruction(AddInstruction);
      if Item.Kind = term_function_call then Instruction.Opcode := expr_op_call_function
      else Instruction.Opcode := expr_op_array_access;
      Instruction.OperandCount := ArgumentCount + 2;
      SetLength(Instruction.Operands, ArgumentCount + 2);
      Instruction.Operands[0] := ResultSlot;
      Instruction.Operands[1] := Item.VariableIndex;
      OperandIndex := 2;
      Reduced := Item.Next;
      while Reduced <> nil do
      begin
        if Reduced.Kind = term_value_slot then
        begin
          Instruction.Operands[OperandIndex] := Reduced.VariableIndex;
          Inc(OperandIndex);
        end
        else if (Reduced.Kind = term_close_paren) or (Reduced.Kind = term_close_bracket) then Break;
        Reduced := Reduced.Next;
      end;
      Item.Kind := term_value_slot;
      Item.Text := '';
      Item.VariableIndex := ResultSlot;
      Reduced := Item;
      while Closing <> Reduced do
      begin
        Item := Closing;
        Closing := Closing.Prev;
        Compiler.DeleteUnit(Item);
      end;
    end
    else if Item.Kind = term_unary_operator then
    begin
      ResultSlot := AddVariable;
      GetVariable(ResultSlot).Kind := expr_var_owned_value;
      Instruction := GetInstruction(AddInstruction);
      if Item.OperatorToken = token_minus then Instruction.Opcode := expr_op_negate
      else InitInstr(Instruction, Item.OperatorToken);
      Instruction.OperandCount := 2;
      SetLength(Instruction.Operands, 2);
      Instruction.Operands[0] := ResultSlot;
      Instruction.Operands[1] := Item.Next.VariableIndex;
      Item.Next.VariableIndex := ResultSlot;
      Reduced := Item.Next;
      Compiler.DeleteUnit(Item);
    end
    else if Item.Kind = term_assignment then
    begin
      Instruction := GetInstruction(AddInstruction);
      Instruction.Opcode := expr_op_assign;
      Instruction.OperandCount := 2;
      SetLength(Instruction.Operands, 2);
      Instruction.Operands[0] := Item.Prev.VariableIndex;
      Instruction.Operands[1] := Item.Next.VariableIndex;
      Reduced := Item.Prev;
      Compiler.DeleteUnit(Item.Next);
      Compiler.DeleteUnit(Item);
    end
    else
    begin
      ResultSlot := AddVariable;
      GetVariable(ResultSlot).Kind := expr_var_owned_value;
      Instruction := GetInstruction(AddInstruction);
      InitInstr(Instruction, Item.OperatorToken);
      Instruction.OperandCount := 3;
      SetLength(Instruction.Operands, 3);
      Instruction.Operands[0] := ResultSlot;
      Instruction.Operands[1] := Item.Prev.VariableIndex;
      Instruction.Operands[2] := Item.Next.VariableIndex;
      Item.Prev.VariableIndex := ResultSlot;
      Reduced := Item.Prev;
      Compiler.DeleteUnit(Item.Next);
      Compiler.DeleteUnit(Item);
    end;
    while (Reduced <> nil) and (Reduced.Prev <> nil) and (Reduced.Prev.Kind = term_open_paren) and
      (Reduced.Next <> nil) and (Reduced.Next.Kind = term_close_paren) do
    begin
      Compiler.DeleteUnit(Reduced.Prev);
      Compiler.DeleteUnit(Reduced.Next);
    end;
  end;
  ResultIndex := Compiler.First.VariableIndex;
  Compiler.Free;
end;
{ @end $7AAA80 }

{ @routine $7ABB58 TExpressionEC_Link }
procedure TExpressionEC.Link(Scope: TVarArrayEC; OnlyUnlinked: Boolean);
var
  i: Integer;
  Slot: TExpressionVarEC;
  Found: TVarEC;
begin
  for i := 0 to VariableCount - 1 do
  begin
    Slot := GetVariable(i);
    if OnlyUnlinked and (Slot.Value <> nil) then Continue;
    if Slot.Kind = expr_var_named_value then
    begin
      Found := Scope.GetVarNE(Slot.Name);
      if Found <> nil then Slot.Value := Found;
    end;
  end;
end;
{ @end $7ABB58 }

{ @routine $7ABBD8 TExpressionEC_Evaluate }
procedure TExpressionEC.Evaluate(Process: TCodeProcessEC; Code: TCodeEC; DebugContext: TScriptDebugState);
var
  LibraryWord: Dword;
  i, j: Integer;
  Instruction: TExpressionInstrEC;
  Dest, Left, Right: TExpressionVarEC;
  Arguments: array of TVarEC;
  Value, IndexValue, Callee, Argument: TVarEC;
  Invocation: TCodeEC;
  LibraryArgumentCount: Integer;
  ResultKind: TScriptValueKind;
  SingleValue: Single;
begin
  i := 0;
  while i < VariableCount do
  begin
    Dest := GetVariable(i);
    if Dest.Kind = expr_var_array_element then Dest.Value := nil;
    Inc(i);
  end;
  i := 0;
  while i < InstructionCount do
  begin
    Instruction := GetInstruction(i);
    if (Instruction.Opcode = expr_op_negate) or (Instruction.Opcode = expr_op_bit_not) or
      (Instruction.Opcode = expr_op_logical_not) then
    begin
      Dest := GetVariable(Instruction.Operands[0]);
      Left := GetVariable(Instruction.Operands[1]);
      case Instruction.Opcode of
        expr_op_negate: Dest.Resolve(Left.Value.ValueKind).OMinus(Left.Resolve(value_empty));
        expr_op_bit_not: Dest.Resolve(Left.Value.ValueKind).OBitNot(Left.Resolve(value_empty));
        expr_op_logical_not: Dest.Resolve(Left.Value.ValueKind).ONot(Left.Resolve(value_empty));
      end;
    end
    else if (Instruction.Opcode <> expr_op_call_function) and (Instruction.Opcode <> expr_op_assign) and
      (Instruction.Opcode <> expr_op_array_access) then
    begin
      Dest := GetVariable(Instruction.Operands[0]);
      Left := GetVariable(Instruction.Operands[1]);
      Right := GetVariable(Instruction.Operands[2]);
      ResultKind := value_empty;
      if (Dest.Value = nil) and (Dest.Kind = expr_var_owned_value) then
      begin
        if (Instruction.Opcode = expr_op_add) or (Instruction.Opcode = expr_op_subtract) or
          (Instruction.Opcode = expr_op_multiply) or (Instruction.Opcode = expr_op_divide) then
          ResultKind := Left.Resolve(value_empty).ValueKind
        else ResultKind := value_int32;
      end;
      case Instruction.Opcode of
        expr_op_add: Dest.Resolve(ResultKind).OAdd(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_subtract: Dest.Resolve(ResultKind).OSub(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_multiply: Dest.Resolve(ResultKind).OMul(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_divide: Dest.Resolve(ResultKind).ODiv(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_modulo: Dest.Resolve(ResultKind).OMod(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_bit_and: Dest.Resolve(ResultKind).OBitAnd(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_bit_or: Dest.Resolve(ResultKind).OBitOr(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_bit_xor: Dest.Resolve(ResultKind).OBitXor(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_logical_and: Dest.Resolve(ResultKind).OAnd(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_logical_or: Dest.Resolve(ResultKind).OOr(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_shift_left: Dest.Resolve(ResultKind).OShl(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_shift_right: Dest.Resolve(ResultKind).OShr(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_equal: Dest.Resolve(ResultKind).OEqual(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_not_equal: Dest.Resolve(ResultKind).ONotEqual(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_less: Dest.Resolve(ResultKind).OLess(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_greater: Dest.Resolve(ResultKind).OMore(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_less_equal: Dest.Resolve(ResultKind).OLessEqual(Left.Resolve(value_empty), Right.Resolve(value_empty));
        expr_op_greater_equal: Dest.Resolve(ResultKind).OMoreEqual(Left.Resolve(value_empty), Right.Resolve(value_empty));
      end;
    end
    else if Instruction.Opcode = expr_op_assign then
    begin
      Dest := GetVariable(Instruction.Operands[0]);
      Left := GetVariable(Instruction.Operands[1]);
      Dest.Resolve(value_empty).Assume(Left.Resolve(value_empty), False);
    end
    else if Instruction.Opcode = expr_op_array_access then
    begin
      Dest := GetVariable(Instruction.Operands[0]);
      Left := GetVariable(Instruction.Operands[1]);
      Value := Left.Resolve(value_empty);
      if Value.ValueKind <> value_array then
        raise ExceptionExpressionEC.Create('Not array:' + Left.Name);
      for j := 2 to Instruction.OperandCount - 1 do
      begin
        Right := GetVariable(Instruction.Operands[j]);
        IndexValue := Right.Resolve(value_empty);
        if IndexValue.ValueKind = value_string then
        begin
          Value := Value.AsArray.GetVarNE(IndexValue.AsString);
          if Value = nil then
            raise ExceptionExpressionEC.Create('Error array. name=' + Left.Resolve(value_empty).Name +
              ' index=' + Right.Value.AsString + ' level=' + IntToStr(j - 1));
        end
        else
        begin
          Value := Value.AsArray.GetItemNE(IndexValue.AsInteger);
          if Value = nil then
            raise ExceptionExpressionEC.Create('Error array. name=' + Left.Resolve(value_empty).Name +
              ' index=' + IntToStr(Right.Value.AsInteger) + ' level=' + IntToStr(j - 1));
        end;
        if (j <> Instruction.OperandCount - 1) and (Value.ValueKind <> value_array) then
          raise ExceptionExpressionEC.Create('Error array:' + Left.Name);
      end;
      Dest.Value := Value;
    end
    else
    begin
      Dest := GetVariable(Instruction.Operands[0]);
      Left := GetVariable(Instruction.Operands[1]);
      Dest.Resolve(value_empty);
      Callee := Left.Resolve(value_empty);
      if Callee.ValueKind = value_library_function then
      begin
        Value := Callee.Resolve;
        if High(Value.LibraryFunData) + 1 - 2 <> Instruction.OperandCount - 2 then
          raise ExceptionExpressionEC.Create('Count variable : ' + Left.Name);
        LibraryArgumentCount := Instruction.OperandCount - 2;
        for j := LibraryArgumentCount - 1 downto 0 do
        begin
          Argument := GetVariable(Instruction.Operands[j + 2]).Resolve(value_empty);
          case TLibraryValueKind(Value.LibraryFunData[2 + j]) of
            library_int32: LibraryWord := Argument.AsInteger;
            library_uint32: LibraryWord := Argument.AsDword;
            library_float32:
              begin
                SingleValue := Argument.AsFloat;
                LibraryWord := PDword(@SingleValue)^;
              end;
            library_wide_cstring:
              begin
                IndexValue := Argument.Resolve;
                if IndexValue.Kind <> value_string then
                  raise ExceptionExpressionEC.Create('Variable not string');
                if Length(IndexValue.StringValue) <= 0 then LibraryWord := 0
                else LibraryWord := Dword(PWideChar(IndexValue.StringValue));
              end;
            library_cell_pointer: LibraryWord := Dword(Argument);
            library_code_context: LibraryWord := Dword(Code);
          else
            LibraryWord := 0;
          end;
          // The caller releases this dynamically built argument stack.
          asm
            push LibraryWord
          end;
        end;
        ScriptCallTrace[ScriptCallTracePosition] := Callee;
        ScriptCallTraceCount := Min(20, ScriptCallTraceCount + 1);
        ScriptCallTracePosition := (ScriptCallTracePosition + 1) mod 20;
        LibraryWord := Value.LibraryFunData[1];
        asm
          call LibraryWord
          mov LibraryWord, eax
        end;
        for j := 0 to LibraryArgumentCount - 1 do
          asm
            pop eax
          end;
        if Value.LibraryFunData[0] = 1 then Dest.Value.AsInteger := LibraryWord
        else if Value.LibraryFunData[0] = 2 then Dest.Value.AsDword := LibraryWord
        else if Value.LibraryFunData[0] = 3 then Dest.Value.AsFloat := PSingle(@LibraryWord)^
        else if Value.LibraryFunData[0] = 4 then
          Dest.Value.AsString := AnsiString('') + PWideChar(LibraryWord);
      end
      else if Callee.ValueKind = value_host_function then
      begin
        SetLength(Arguments, Instruction.OperandCount - 1);
        Arguments[0] := Dest.Value;
        Dest.Value.ResetKind(value_empty);
        for j := 2 to Instruction.OperandCount - 1 do
        begin
          Argument := GetVariable(Instruction.Operands[j]).Resolve(value_empty);
          Arguments[j - 1] := Argument;
        end;
        if Code <> nil then
        begin
          Code.Process := Process;
          Code.DebugContext := DebugContext;
        end;
        ScriptCallTrace[ScriptCallTracePosition] := Callee;
        ScriptCallTraceCount := Min(20, ScriptCallTraceCount + 1);
        ScriptCallTracePosition := (ScriptCallTracePosition + 1) mod 20;
        TExpressionCallback(Callee.AsExternFun)(Arguments, Code);
      end
      else if Callee.ValueKind = value_script_function then
      begin
        if Callee.AsFunction.LocalVar.NamedItems['funBaseVarCount'].AsInteger < Instruction.OperandCount - 2 then
          raise ExceptionExpressionEC.Create('Count var error. fun:' + Left.Name);
        Invocation := TCodeEC.Create;
        Invocation.Parent := Callee.AsFunction;
        Invocation.CopyFromFast(Callee.AsFunction);
        for j := 2 to Instruction.OperandCount - 1 do
        begin
          Argument := GetVariable(Instruction.Operands[j]).Resolve(value_empty);
          if Invocation.LocalVar[j - 2].Kind = value_reference then
            Invocation.LocalVar[j - 2].SetRef(Argument)
          else Invocation.LocalVar[j - 2].Assume(Argument, False);
        end;
        try
          Invocation.LocalVar.NamedItems['result'].SetRef(Dest.Value);
          if DebugContext = nil then Invocation.Run(Process)
          else Invocation.RunDebug(Process, DebugContext);
          ScriptCallTrace[ScriptCallTracePosition] := Callee;
          ScriptCallTraceCount := Min(20, ScriptCallTraceCount + 1);
          ScriptCallTracePosition := (ScriptCallTracePosition + 1) mod 20;
        except
          on E: Exception do
          begin
            Invocation.Free;
            if E.ClassName = 'EBreakMessageGI' then raise;
            ScriptCallTrace[ScriptCallTracePosition] := Callee;
            ScriptCallTraceCount := Min(20, ScriptCallTraceCount + 1);
            ScriptCallTracePosition := (ScriptCallTracePosition + 1) mod 20;
            raise ExceptionExpressionEC.Create('Error in function ' + Callee.Name +
              ' (' + E.ClassName + ' ' + E.Message + ')');
          end;
        end;
        Invocation.Free;
      end
      else raise ExceptionExpressionEC.Create('Not fun:' + Left.Name);
    end;
    Inc(i);
  end;
end;
{ @end $7ABBD8 }

{ @routine $7ACE60 TExpressionEC_GetResult }
function TExpressionEC.GetResult: TVarEC;
begin
  if (ResultIndex < 0) or (GetVariable(ResultIndex).Value = nil) then
    raise ExceptionExpressionEC.Create('Not link var return');
  Result := GetVariable(ResultIndex).Value;
end;
{ @end $7ACE60 }

{ @routine $7ACEC0 TCompilerEC_Create }
constructor TCompilerEC.Create;
begin
  inherited Create;
end;
{ @end $7ACEC0 }

{ @routine $7ACEF8 TCompilerEC_Destroy }
destructor TCompilerEC.Destroy;
begin
  Clear;
  inherited Destroy;
end;
{ @end $7ACEF8 }

{ @routine $7ACF24 TCompilerEC_Clear }
procedure TCompilerEC.Clear;
begin
  while First <> nil do DeleteUnit(Last);
end;
{ @end $7ACF24 }

{ @routine $7ACF3C TCompilerEC_AddUnit }
function TCompilerEC.AddUnit: TCompilerUnitEC;
var
  Item: TCompilerUnitEC;
begin
  Item := TCompilerUnitEC.Create;
  if Last <> nil then Last.Next := Item;
  Item.Prev := Last;
  Item.Next := nil;
  Last := Item;
  if First = nil then First := Item;
  Result := Item;
end;
{ @end $7ACF3C }

{ @routine $7ACF70 TCompilerEC_DeleteUnit }
procedure TCompilerEC.DeleteUnit(UnitNode: TCompilerUnitEC);
begin
  if UnitNode.Prev <> nil then UnitNode.Prev.Next := UnitNode.Next;
  if UnitNode.Next <> nil then UnitNode.Next.Prev := UnitNode.Prev;
  if Last = UnitNode then Last := UnitNode.Prev;
  if First = UnitNode then First := UnitNode.Next;
  UnitNode.Free;
end;
{ @end $7ACF70 }

{ @routine $7ACFAC TCompilerEC_FindReducibleOperator }
function TCompilerEC.FindReducibleOperator: TCompilerUnitEC;
const
  precedence_unary = 0;
  precedence_multiply = 1;
  precedence_add = 2;
  precedence_shift = 3;
  precedence_compare = 4;
  precedence_bit_and = 5;
  precedence_bit_xor = 6;
  precedence_bit_or = 7;
  precedence_and = 8;
  precedence_or = 9;
  precedence_assign = 10;
var
  i: Integer;
  Item, Following: TCompilerUnitEC;
  Candidates: array[precedence_unary..precedence_assign] of TCompilerUnitEC;
begin
  for i := Low(Candidates) to High(Candidates) do Candidates[i] := nil;
  Item := First;
  while Item <> nil do
  begin
    if Item.Kind = term_unary_operator then
    begin
      if (Item.Next <> nil) and (Item.Next.Kind = term_value_slot) and (Candidates[precedence_unary] = nil) then Candidates[precedence_unary] := Item;
    end
    else if Item.Kind = term_binary_operator then
    begin
      if (Item.Prev.Kind = term_value_slot) and (Item.Next.Kind = term_value_slot) then
      begin
        Following := Item.Next.Next;
        while Following <> nil do
        begin
          if (Following.Kind = term_open_paren) or (Following.Kind = term_open_bracket) or
            (Following.Kind = term_function_call) then Break;
          if (Following.Kind = term_close_paren) or (Following.Kind = term_close_bracket) then Break;
          Following := Following.Next;
        end;
        if (Following = nil) or ((Following.Kind <> term_open_paren) and
          (Following.Kind <> term_open_bracket) and (Following.Kind <> term_function_call)) then
        begin
          if (Item.OperatorToken = token_multiply) or (Item.OperatorToken = token_divide) or
            (Item.OperatorToken = token_modulo) then
          begin
            if Candidates[precedence_multiply] = nil then Candidates[precedence_multiply] := Item;
          end
          else if (Item.OperatorToken = token_plus) or (Item.OperatorToken = token_minus) then
          begin
            if Candidates[precedence_add] = nil then Candidates[precedence_add] := Item;
          end
          else if (Item.OperatorToken = token_shift_left) or (Item.OperatorToken = token_shift_right) then
          begin
            if Candidates[precedence_shift] = nil then Candidates[precedence_shift] := Item;
          end
          else if (Item.OperatorToken = token_equal) or (Item.OperatorToken = token_not_equal) or
            (Item.OperatorToken = token_less) or (Item.OperatorToken = token_greater) or
            (Item.OperatorToken = token_less_equal) or (Item.OperatorToken = token_greater_equal) then
          begin
            if Candidates[precedence_compare] = nil then Candidates[precedence_compare] := Item;
          end
          else if Item.OperatorToken = token_bit_and then
          begin
            if Candidates[precedence_bit_and] = nil then Candidates[precedence_bit_and] := Item;
          end
          else if Item.OperatorToken = token_bit_xor then
          begin
            if Candidates[precedence_bit_xor] = nil then Candidates[precedence_bit_xor] := Item;
          end
          else if Item.OperatorToken = token_bit_or then
          begin
            if Candidates[precedence_bit_or] = nil then Candidates[precedence_bit_or] := Item;
          end
          else if Item.OperatorToken = token_logical_and then
          begin
            if Candidates[precedence_and] = nil then Candidates[precedence_and] := Item;
          end
          else if Item.OperatorToken = token_logical_or then
          begin
            if Candidates[precedence_or] = nil then Candidates[precedence_or] := Item;
          end;
        end;
      end;
    end
    else if Item.Kind = term_assignment then
    begin
      if (Item.Prev.Kind = term_value_slot) and (Item.Next.Kind = term_value_slot) and
        (Candidates[precedence_assign] = nil) then Candidates[precedence_assign] := Item;
    end;
    Item := Item.Next;
  end;
  for i := Low(Candidates) to High(Candidates) do
    if Candidates[i] <> nil then
    begin
      Result := Candidates[i];
      Exit;
    end;
  Result := nil;
end;
{ @end $7ACFAC }

{ @routine $7AD1C0 TCompilerEC_FindReducibleIndex }
function TCompilerEC.FindReducibleIndex: TCompilerUnitEC;
var
  Item, Following: TCompilerUnitEC;
begin
  Item := First;
  while Item <> nil do
  begin
    if Item.Kind = term_array_access then
    begin
      Following := Item.Next;
      while Following <> nil do
      begin
        if Following.Kind = term_close_bracket then
        begin
          Result := Item;
          Exit;
        end;
        if (Following.Kind <> term_comma) and (Following.Kind <> term_value_slot) then Break;
        Following := Following.Next;
      end;
    end;
    Item := Item.Next;
  end;
  Result := nil;
end;
{ @end $7AD1C0 }

{ @routine $7AD204 TCompilerEC_FindReducibleCall }
function TCompilerEC.FindReducibleCall: TCompilerUnitEC;
var
  Item, Following: TCompilerUnitEC;
begin
  Item := First;
  while Item <> nil do
  begin
    if Item.Kind = term_function_call then
    begin
      Following := Item.Next;
      while Following <> nil do
      begin
        if Following.Kind = term_close_paren then
        begin
          Result := Item;
          Exit;
        end;
        if (Following.Kind <> term_comma) and (Following.Kind <> term_value_slot) then Break;
        Following := Following.Next;
      end;
    end;
    Item := Item.Next;
  end;
  Result := nil;
end;
{ @end $7AD204 }

{ @routine $7AD248 TCodeUnitEC_Destroy }
destructor TCodeUnitEC.Destroy;
begin
  if Expression <> nil then
  begin
    Expression.Free;
    Expression := nil;
  end;
  inherited Destroy;
end;
{ @end $7AD248 }

{ @routine $7AD280 TCodeProcessEC_Create }
constructor TCodeProcessEC.Create;
begin
  inherited Create;
  Handlers := TList.Create;
  Exceptions := TList.Create;
end;
{ @end $7AD280 }

{ @routine $7AD2D4 TCodeProcessEC_Destroy }
destructor TCodeProcessEC.Destroy;
begin
  Clear;
  Handlers.Free;
  Handlers := nil;
  Exceptions.Free;
  Exceptions := nil;
  inherited Destroy;
end;
{ @end $7AD2D4 }

{ @routine $7AD31C TCodeProcessEC_Clear }
procedure TCodeProcessEC.Clear;
var
  Handler: PCodeExceptionHandler;
  Value: PVarEC;
  i: Integer;
begin
  for i := 0 to Handlers.Count - 1 do
  begin
    Handler := Handlers[i];
    HeapFree(GetProcessHeap, 0, Handler);
  end;
  Handlers.Clear;
  for i := 0 to Exceptions.Count - 1 do
  begin
    Value := Exceptions[i];
    if Value^ <> nil then
    begin
      Value^.Free;
      Value^ := nil;
    end;
    HeapFree(GetProcessHeap, 0, Value);
  end;
  Exceptions.Clear;
end;
{ @end $7AD31C }

{ @routine $7AD3A0 TCodeProcessEC_PushHandler }
procedure TCodeProcessEC.PushHandler(Code: TCodeEC; Handler: TCodeUnitEC);
var
  Entry: PCodeExceptionHandler;
begin
  Entry := HeapAlloc(GetProcessHeap, 0, SizeOf(TCodeExceptionHandler));
  Entry.Code := Code;
  Entry.Handler := Handler;
  Handlers.Add(Entry);
end;
{ @end $7AD3A0 }

{ @routine $7AD3CC TCodeProcessEC_PopHandler }
procedure TCodeProcessEC.PopHandler;
var
  Entry: PCodeExceptionHandler;
  Count: Integer;
begin
  Count := Handlers.Count;
  if Count < 1 then Exit;
  Entry := Handlers[Count - 1];
  HeapFree(GetProcessHeap, 0, Entry);
  Handlers.Delete(Count - 1);
end;
{ @end $7AD3CC }

{ @routine $7AD408 TCodeProcessEC_GetHandler }
function TCodeProcessEC.GetHandler: PCodeExceptionHandler;
var
  Count: Integer;
begin
  Count := Handlers.Count;
  if Count < 1 then Result := nil
  else Result := Handlers[Count - 1];
end;
{ @end $7AD408 }

{ @routine $7AD420 TCodeProcessEC_PushException }
procedure TCodeProcessEC.PushException(Value: TVarEC);
var
  Entry: PVarEC;
begin
  Entry := HeapAlloc(GetProcessHeap, 0, SizeOf(TVarEC));
  Entry^ := TVarEC.Create(Value.ValueKind);
  Entry^.Assume(Value, False);
  Exceptions.Add(Entry);
end;
{ @end $7AD420 }

{ @routine $7AD46C TCodeProcessEC_PopException }
procedure TCodeProcessEC.PopException;
var
  Entry: PVarEC;
  Count: Integer;
begin
  Count := Exceptions.Count;
  if Count < 1 then Exit;
  Entry := Exceptions[Count - 1];
  HeapFree(GetProcessHeap, 0, Entry);
  Exceptions.Delete(Count - 1);
end;
{ @end $7AD46C }

{ @routine $7AD4A8 TCodeProcessEC_GetException }
function TCodeProcessEC.GetException: PVarEC;
var
  Count: Integer;
begin
  Count := Exceptions.Count;
  if Count < 1 then Result := nil
  else Result := Exceptions[Count - 1];
end;
{ @end $7AD4A8 }

{ @routine $7AD4C0 TCodeProcessEC_RaiseUnhandledExceptions }
procedure TCodeProcessEC.RaiseUnhandledExceptions;
var
  Entry: PVarEC;
  Text: WideString;
  i: Integer;
begin
  Text := '';
  for i := 0 to Exceptions.Count - 1 do
  begin
    Entry := Exceptions[i];
    if i > 0 then Text := Text + #13#10;
    Text := Text + 'Exception: ' + Entry^.AsString;
  end;
  if Text <> '' then raise ExceptionExpressionEC.Create(Text);
end;
{ @end $7AD4C0 }

{ @routine $7AD5C4 TCodeEC_Create }
constructor TCodeEC.Create;
begin
  inherited Create;
  LocalVar := TVarArrayEC.Create;
  ScriptFunLinked := False;
end;
{ @end $7AD5C4 }

{ @routine $7AD60C TCodeEC_Destroy }
destructor TCodeEC.Destroy;
begin
  Clear;
  LocalVar.Free;
  inherited Destroy;
end;
{ @end $7AD60C }

{ @routine $7AD640 TCodeEC_Clear }
procedure TCodeEC.Clear;
begin
  while First <> nil do DeleteCodeUnit(Last);
  LocalVar.Clear;
  ScriptFunLinked := False;
end;
{ @end $7AD640 }

{ @routine $7AD664 TCodeEC_CopyFrom }
procedure TCodeEC.CopyFrom(Source: TCodeEC);
var
  Dest, Src, DestTarget, SrcTarget: TCodeUnitEC;
begin
  Clear;
  IsClassDefinition := Source.IsClassDefinition;
  Name := Source.Name;
  Parent := Source.Parent;
  Src := Source.First;
  while Src <> nil do
  begin
    Dest := AddCodeUnit;
    Dest.Opcode := Src.Opcode;
    Dest.SourceStart := Src.SourceStart;
    Dest.SourceLength := Src.SourceLength;
    Dest.SourceContext := Src.SourceContext;
    Dest.Target := Src.Target;
    Dest.Breakpoint := Src.Breakpoint;
    Dest.Expression := nil;
    if Src.Expression <> nil then
    begin
      Dest.Expression := TExpressionEC.Create;
      Dest.Expression.CopyFrom(Src.Expression);
    end;
    Src := Src.Next;
  end;
  Src := Source.First;
  Dest := First;
  while Src <> nil do
  begin
    if Src.Target <> nil then
    begin
      SrcTarget := Source.First;
      DestTarget := First;
      while SrcTarget <> nil do
      begin
        if Src.Target = SrcTarget then Dest.Target := DestTarget;
        SrcTarget := SrcTarget.Next;
        DestTarget := DestTarget.Next;
      end;
    end;
    Src := Src.Next;
    Dest := Dest.Next;
  end;
  LocalVar.CopyFrom(Source.LocalVar, False);
  ScriptFunLinked := Source.ScriptFunLinked;
end;
{ @end $7AD664 }

{ @routine $7AD758 TCodeEC_CopyFromFast }
procedure TCodeEC.CopyFromFast(Source: TCodeEC);
var
  Dest, Src, DestTarget, SrcTarget: TCodeUnitEC;
begin
  Clear;
  Src := Source.First;
  while Src <> nil do
  begin
    Dest := AddCodeUnit;
    Dest.Opcode := Src.Opcode;
    Dest.SourceStart := Src.SourceStart;
    Dest.SourceLength := Src.SourceLength;
    Dest.SourceContext := Src.SourceContext;
    Dest.Target := Src.Target;
    Dest.Breakpoint := Src.Breakpoint;
    Dest.Expression := nil;
    if Src.Expression <> nil then
    begin
      Dest.Expression := TExpressionEC.Create;
      Dest.Expression.CopyFromFast(Src.Expression);
    end;
    Src := Src.Next;
  end;
  Src := Source.First;
  Dest := First;
  while Src <> nil do
  begin
    if Src.Target <> nil then
    begin
      SrcTarget := Source.First;
      DestTarget := First;
      while SrcTarget <> nil do
      begin
        if Src.Target = SrcTarget then Dest.Target := DestTarget;
        SrcTarget := SrcTarget.Next;
        DestTarget := DestTarget.Next;
      end;
    end;
    Src := Src.Next;
    Dest := Dest.Next;
  end;
  LocalVar.CopyFrom(Source.LocalVar, False);
  Src := Source.First;
  Dest := First;
  while Src <> nil do
  begin
    if Src.ExceptionVar <> nil then Dest.ExceptionVar := LocalVar.GetVarNE(Src.ExceptionVar.Name);
    Src := Src.Next;
    Dest := Dest.Next;
  end;
  ScriptFunLinked := Source.ScriptFunLinked;
end;
{ @end $7AD758 }

{ @routine $7AD858 TCodeEC_FindVar }
function TCodeEC.FindVar(Name: WideString): TVarEC;
var
  Item: TVarEC;
  i: Integer;
begin
  Result := LocalVar.GetVarNE(Name);
  if Result <> nil then Exit
  else for i := 0 to LocalVar.Count - 1 do
  begin
    Item := LocalVar[i];
    if (Item.Kind = value_script_function) and Item.FunctionValue.IsClassDefinition then
    begin
      Result := Item.FunctionValue.FindVar(Name);
      if Result <> nil then Exit;
    end;
  end;
end;
{ @end $7AD858 }

{ @routine $7AD8F8 TCodeEC_DeleteCodeUnit }
procedure TCodeEC.DeleteCodeUnit(CodeUnit: TCodeUnitEC);
begin
  if CodeUnit.Prev <> nil then CodeUnit.Prev.Next := CodeUnit.Next;
  if CodeUnit.Next <> nil then CodeUnit.Next.Prev := CodeUnit.Prev;
  if Last = CodeUnit then Last := CodeUnit.Prev;
  if First = CodeUnit then First := CodeUnit.Next;
  CodeUnit.Free;
end;
{ @end $7AD8F8 }

{ @routine $7AD934 TCodeEC_AddCodeUnit }
function TCodeEC.AddCodeUnit: TCodeUnitEC;
var
  Item: TCodeUnitEC;
begin
  Item := TCodeUnitEC.Create;
  if Last <> nil then Last.Next := Item;
  Item.Prev := Last;
  Item.Next := nil;
  Last := Item;
  if First = nil then First := Item;
  Result := Item;
end;
{ @end $7AD934 }

{ @routine $7AD968 TCodeEC_InsertCodeUnitBefore }
function TCodeEC.InsertCodeUnitBefore(BeforeUnit: TCodeUnitEC): TCodeUnitEC;
var
  Item: TCodeUnitEC;
begin
  if BeforeUnit = nil then
  begin
    Result := AddCodeUnit;
    Exit;
  end;
  Item := TCodeUnitEC.Create;
  Item.Prev := BeforeUnit.Prev;
  Item.Next := BeforeUnit;
  if BeforeUnit.Prev <> nil then BeforeUnit.Prev.Next := Item;
  BeforeUnit.Prev := Item;
  if First = BeforeUnit then First := Item;
  Result := Item;
end;
{ @end $7AD968 }

{ @routine $7AD9AC TCodeEC_Compile }
function TCodeEC.Compile(Analyzer: TCodeAnalyzerEC; SourceContext: Pointer; IncludeResolver: TScriptIncludeResolver; FirstToken: TCodeAnalyzerUnitEC; NextToken: PCodeAnalyzerUnitEC): WideString;
begin
  Result := '';
  if FirstToken = nil then FirstToken := Analyzer.First;
  Result := CompileBlock(Analyzer, SourceContext, IncludeResolver, FirstToken, nil, NextToken, nil, nil, nil);
end;
{ @end $7AD9AC }

{ @routine $7ADE58 TCodeEC_CompileBlock }
function TCodeEC.CompileBlock(Analyzer: TCodeAnalyzerEC; SourceContext: Pointer; IncludeResolver: TScriptIncludeResolver; Token: TCodeAnalyzerUnitEC; BeforeUnit: TCodeUnitEC; NextToken, StatementEnd: PCodeAnalyzerUnitEC; BreakTarget, ContinueTarget: TCodeUnitEC): WideString;
var
  Included: TCodeAnalyzerEC;
  IncludedContext: Pointer;
  Next: TCodeAnalyzerUnitEC;
  Keyword: WideString;
  Item, LoopStart, StepStart, EndLabel, Branch: TCodeUnitEC;
  Depth: Integer;
  Value, BaseValue: TVarEC;
  Definition: TCodeEC;
  ParameterCount: Integer;
  FloatValue: Double;
  DwordValue: Dword;
  IntValue: Integer;
  Text: WideString;
  InsertSource: Boolean;

  // @nested $7AD9FC AddScriptLocal
  procedure AddScriptLocal(TypeName, Name: WideString); // @addr $7AD9FC
  begin
    if TypeName = 'unknown' then LocalVar.Add(Name, value_empty)
    else if TypeName = 'int' then LocalVar.Add(Name, value_int32)
    else if TypeName = 'dword' then LocalVar.Add(Name, value_uint32)
    else if TypeName = 'float' then LocalVar.Add(Name, value_float64)
    else if TypeName = 'str' then LocalVar.Add(Name, value_string)
    else if TypeName = 'ref' then LocalVar.Add(Name, value_reference)
    else if TypeName = 'array' then LocalVar.Add(Name, value_array);
  end;

  // @nested $7ADBB8 IsScriptLocalDeclaration
  function IsScriptLocalDeclaration(Token: TCodeAnalyzerUnitEC): Boolean; // @addr $7ADBB8
  begin
    Result := (Token <> nil) and (Token.Next <> nil) and
      (Token.Next.TokenKind = token_unquoted_text) and (Token.TokenKind = token_unquoted_text) and
      ((Token.Text = 'unknown') or (Token.Text = 'int') or (Token.Text = 'dword') or
       (Token.Text = 'float') or (Token.Text = 'str') or (Token.Text = 'ref') or
       (Token.Text = 'array')) and IsNonIntegerScriptText(Token.Next.Text);
  end;

  // @nested $7ADCC4 CompileScriptLocals
  function CompileScriptLocals(var Token: TCodeAnalyzerUnitEC): WideString; // @addr $7ADCC4
  var
    Item: TCodeUnitEC;
    Next: TCodeAnalyzerUnitEC;
    TypeName: WideString;
  begin
    Result := '';
    TypeName := Token.Text;
    Token := Token.Next;
    while (Token.TokenKind = token_unquoted_text) and IsNonIntegerScriptText(Token.Text) do
    begin
      if LocalVar.GetVarNE(Token.Text) <> nil then
      begin
        Result := FormatScriptError(0, Token.SourceStart);
        Exit;
      end;
      AddScriptLocal(TypeName, Token.Text);
      if Token.Next = nil then
      begin
        Result := FormatScriptError(0, Token.SourceStart + Token.SourceLength);
        Exit;
      end;
      Token := Token.Next;
      if Token.TokenKind = token_comma then
      begin
        Token := Token.Next;
        Continue;
      end;
      if Token.TokenKind = token_assign then
      begin
        Item := InsertCodeUnitBefore(BeforeUnit);
        Item.Opcode := code_evaluate;
        Item.Expression := TExpressionEC.Create;
        Item.SourceStart := Token.Prev.SourceStart;
        Item.SourceLength := 0;
        Item.SourceContext := SourceContext;
        Result := Item.Expression.Compile(Analyzer, Token.Prev, nil, @Next);
        if Result <> '' then Exit;
        Item.SourceLength := Next.Prev.SourceStart + Next.Prev.SourceLength - Item.SourceStart;
        Token := Next;
        if Token.TokenKind = token_comma then Token := Token.Next;
      end;
    end;
  end;

begin
  Result := '';
  Depth := 0;
  while Token <> nil do
  begin
    if Token.TokenKind = token_unquoted_text then
    begin
      Keyword := LowerCase(AnsiString(Token.Text));
      if IsScriptLocalDeclaration(Token) then
      begin
        Result := CompileScriptLocals(Token);
        if Result <> '' then Exit;
        if Token.TokenKind <> token_semicolon then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Exit;
        end;
        Token := Token.Next;
        if (StatementEnd <> nil) and (Depth = 0) then
        begin
          StatementEnd^ := Token;
          Exit;
        end;
        Continue;
      end
      else if Keyword = 'if' then
      begin
        EndLabel := InsertCodeUnitBefore(BeforeUnit);
        EndLabel.Opcode := code_label;
        EndLabel.SourceStart := 0;
        EndLabel.SourceLength := 0;
        EndLabel.SourceContext := SourceContext;
        while True do
        begin
          if Token.Next = nil then
          begin
            Result := FormatScriptError(0, Token.SourceStart);
            Exit;
          end;
          if (Token.Next.TokenKind <> token_open_paren) or (Token.Next.Next = nil) then
          begin
            Result := FormatScriptError(0, Token.Next.SourceStart);
            Exit;
          end;
          Item := InsertCodeUnitBefore(EndLabel);
          Item.Opcode := code_jump_if_false;
          Item.SourceStart := Token.SourceStart;
          Item.SourceLength := 0;
          Item.SourceContext := SourceContext;
          Item.Target := EndLabel;
          Item.Expression := TExpressionEC.Create;
          Result := Item.Expression.Compile(Analyzer, Token.Next.Next, nil, @Next);
          if Result <> '' then Exit;
          if Next = nil then
          begin
            Result := FormatScriptError(0, Token.SourceStart);
            Exit;
          end;
          if Next.TokenKind <> token_close_paren then
          begin
            Result := FormatScriptError(0, Next.SourceStart);
            Exit;
          end;
          Token := Next.Next;
          Item.SourceLength := Next.SourceStart - Item.SourceStart + Next.SourceLength;
          Branch := Item;
          if Token = nil then raise ExceptionExpressionEC.Create('Compiler error, code ends abruptly');
          Item := InsertCodeUnitBefore(EndLabel);
          Item.Opcode := code_jump;
          Item.SourceStart := Token.SourceStart;
          Item.SourceLength := 0;
          Item.SourceContext := SourceContext;
          Item.Target := EndLabel;
          LoopStart := Item;
          if Token.TokenKind = token_semicolon then Token := Token.Next
          else
          begin
            Result := CompileBlock(Analyzer, SourceContext, IncludeResolver, Token, LoopStart,
              NextToken, @Token, BreakTarget, ContinueTarget);
            if Result <> '' then Exit;
          end;
          if Token = nil then Exit;
          if Token.TokenKind <> token_unquoted_text then Break;
          Keyword := LowerCase(AnsiString(Token.Text));
          if Keyword <> 'else' then Break;
          Item := InsertCodeUnitBefore(EndLabel);
          Item.Opcode := code_label;
          Item.SourceStart := 0;
          Item.SourceLength := 0;
          Item.SourceContext := SourceContext;
          Branch.Target := Item;
          if (Token.Next <> nil) and (Token.Next.TokenKind = token_unquoted_text) and
            (LowerCase(AnsiString(Token.Next.Text)) = 'if') then
          begin
            Token := Token.Next;
            Continue;
          end;
          if Token.Next = nil then
          begin
            Result := FormatScriptError(0, Token.SourceStart);
            Exit;
          end;
          if Token.Next.TokenKind = token_semicolon then Continue;
          Result := CompileBlock(Analyzer, SourceContext, IncludeResolver, Token.Next, EndLabel,
            NextToken, @Token, BreakTarget, ContinueTarget);
          if Result <> '' then Exit;
          if (StatementEnd <> nil) and (Depth = 0) then
          begin
            StatementEnd^ := Token;
            Exit;
          end;
          Break;
        end;
        Continue;
      end
      else if Keyword = 'while' then
      begin
        EndLabel := InsertCodeUnitBefore(BeforeUnit);
        EndLabel.Opcode := code_label;
        EndLabel.SourceStart := 0;
        EndLabel.SourceLength := 0;
        EndLabel.SourceContext := SourceContext;
        if Token.Next = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Exit;
        end;
        if (Token.Next.TokenKind <> token_open_paren) or (Token.Next.Next = nil) then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart);
          Exit;
        end;
        Item := InsertCodeUnitBefore(EndLabel);
        Item.Opcode := code_jump_if_false;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := 0;
        Item.SourceContext := SourceContext;
        Item.Target := EndLabel;
        Item.Expression := TExpressionEC.Create;
        Result := Item.Expression.Compile(Analyzer, Token.Next.Next, nil, @Next);
        if Result <> '' then Exit;
        if Next = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Exit;
        end;
        if Next.TokenKind <> token_close_paren then
        begin
          Result := FormatScriptError(0, Next.SourceStart);
          Exit;
        end;
        Token := Next.Next;
        Item.SourceLength := Next.SourceStart - Item.SourceStart + Next.SourceLength;
        LoopStart := Item;
        Item := InsertCodeUnitBefore(EndLabel);
        Item.Opcode := code_jump;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := 0;
        Item.SourceContext := SourceContext;
        Item.Target := LoopStart;
        if Token.TokenKind = token_semicolon then Token := Token.Next
        else
        begin
          Result := CompileBlock(Analyzer, SourceContext, IncludeResolver, Token, Item,
            NextToken, @Token, EndLabel, LoopStart);
          if Result <> '' then Exit;
        end;
        if (StatementEnd <> nil) and (Depth = 0) then
        begin
          StatementEnd^ := Token;
          Exit;
        end;
        Continue;
      end
      else if Keyword = 'for' then
      begin
        if Token.Next = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Exit;
        end;
        if Token.Next.TokenKind <> token_open_paren then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart);
          Exit;
        end;
        if Token.Next.Next = nil then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart + Token.Next.SourceLength);
          Exit;
        end;
        Token := Token.Next.Next;
        if Token.TokenKind <> token_semicolon then
        begin
          if IsScriptLocalDeclaration(Token) then
          begin
            Result := CompileScriptLocals(Token);
            if Result <> '' then Exit;
          end
          else
          begin
            while True do
            begin
              Item := InsertCodeUnitBefore(BeforeUnit);
              Item.Opcode := code_evaluate;
              Item.SourceStart := Token.SourceStart;
              Item.SourceLength := 0;
              Item.SourceContext := SourceContext;
              Item.Expression := TExpressionEC.Create;
              Result := Item.Expression.Compile(Analyzer, Token, nil, @Next);
              if Result <> '' then Exit;
              if Next = nil then
              begin
                Result := FormatScriptError(0, Token.SourceStart);
                Exit;
              end;
              Item.SourceLength := Next.SourceStart - Item.SourceStart + Next.SourceLength;
              if Next.TokenKind = token_semicolon then
              begin
                Token := Next;
                Break;
              end
              else if Next.TokenKind = token_comma then Token := Next.Next
              else
              begin
                Result := FormatScriptError(0, Next.SourceStart);
                Exit;
              end;
            end;
          end;
        end;
        if Token.TokenKind <> token_semicolon then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Exit;
        end;
        if Token.Next = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart + Token.SourceLength);
          Exit;
        end;
        Token := Token.Next;
        EndLabel := InsertCodeUnitBefore(BeforeUnit);
        EndLabel.Opcode := code_label;
        EndLabel.SourceStart := 0;
        EndLabel.SourceLength := 0;
        EndLabel.SourceContext := SourceContext;
        if Token.TokenKind = token_semicolon then
        begin
          Item := InsertCodeUnitBefore(EndLabel);
          Item.Opcode := code_label;
          Item.SourceStart := Token.SourceStart;
          Item.SourceLength := 0;
          Item.SourceContext := SourceContext;
          Token := Token.Next;
        end
        else
        begin
          Item := InsertCodeUnitBefore(EndLabel);
          Item.Opcode := code_jump_if_false;
          Item.SourceStart := Token.SourceStart;
          Item.SourceLength := 0;
          Item.SourceContext := SourceContext;
          Item.Target := EndLabel;
          Item.Expression := TExpressionEC.Create;
          Result := Item.Expression.Compile(Analyzer, Token, nil, @Next);
          if Result <> '' then Exit;
          if Next = nil then
          begin
            Result := FormatScriptError(0, Token.SourceStart);
            Exit;
          end;
          if Next.TokenKind <> token_semicolon then
          begin
            Result := FormatScriptError(0, Next.SourceStart);
            Exit;
          end;
          if Next.Next = nil then
          begin
            Result := FormatScriptError(0, Next.SourceStart + Next.SourceLength);
            Exit;
          end;
          Token := Next.Next;
          Item.SourceLength := Next.Prev.SourceStart - Item.SourceStart + Next.Prev.SourceLength;
        end;
        LoopStart := Item;
        Item := InsertCodeUnitBefore(LoopStart);
        Item.Opcode := code_jump;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := 0;
        Item.SourceContext := SourceContext;
        Item.Target := LoopStart;
        StepStart := nil;
        if Token.TokenKind = token_close_paren then
        begin
          Item := InsertCodeUnitBefore(LoopStart);
          Item.Opcode := code_label;
          Item.SourceStart := Token.SourceStart;
          Item.SourceLength := 0;
          Item.SourceContext := SourceContext;
          StepStart := Item;
          Token := Token.Next;
        end
        else
        begin
          while True do
          begin
            Item := InsertCodeUnitBefore(LoopStart);
            Item.Opcode := code_evaluate;
            Item.SourceStart := Token.SourceStart;
            Item.SourceLength := 0;
            Item.SourceContext := SourceContext;
            Item.Expression := TExpressionEC.Create;
            Result := Item.Expression.Compile(Analyzer, Token, nil, @Next);
            if Result <> '' then Exit;
            if Next = nil then
            begin
              Result := FormatScriptError(0, Token.SourceStart);
              Exit;
            end;
            Item.SourceLength := Next.Prev.SourceStart - Item.SourceStart + Next.Prev.SourceLength;
            if StepStart = nil then StepStart := Item;
            if Next.TokenKind = token_close_paren then
            begin
              Token := Next.Next;
              Break;
            end
            else if Next.TokenKind = token_comma then Token := Next.Next
            else
            begin
              Result := FormatScriptError(0, Next.SourceStart);
              Exit;
            end;
          end;
        end;
        Item := InsertCodeUnitBefore(EndLabel);
        Item.Opcode := code_jump;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := 0;
        Item.SourceContext := SourceContext;
        Item.Target := StepStart;
        if Token.TokenKind = token_semicolon then Token := Token.Next
        else
        begin
          Result := CompileBlock(Analyzer, SourceContext, IncludeResolver, Token, Item,
            NextToken, @Token, EndLabel, StepStart);
          if Result <> '' then Exit;
        end;
        if (StatementEnd <> nil) and (Depth = 0) then
        begin
          StatementEnd^ := Token;
          Exit;
        end;
        Continue;
      end
      else if Keyword = 'break' then
      begin
        if (BreakTarget = nil) or (Token.Next = nil) then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Exit;
        end;
        if Token.Next.TokenKind <> token_semicolon then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart);
          Exit;
        end;
        Item := InsertCodeUnitBefore(BeforeUnit);
        Item.Opcode := code_jump;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.Next.SourceStart - Token.SourceStart + Token.Next.SourceLength;
        Item.SourceContext := SourceContext;
        Item.Target := BreakTarget;
        Token := Token.Next.Next;
        if (StatementEnd <> nil) and (Depth = 0) then
        begin
          StatementEnd^ := Token;
          Exit;
        end;
        Continue;
      end
      else if Keyword = 'continue' then
      begin
        if (ContinueTarget = nil) or (Token.Next = nil) then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Exit;
        end;
        if Token.Next.TokenKind <> token_semicolon then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart);
          Exit;
        end;
        Item := InsertCodeUnitBefore(BeforeUnit);
        Item.Opcode := code_jump;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.Next.SourceStart - Token.SourceStart + Token.Next.SourceLength;
        Item.SourceContext := SourceContext;
        Item.Target := ContinueTarget;
        Token := Token.Next.Next;
        if (StatementEnd <> nil) and (Depth = 0) then
        begin
          StatementEnd^ := Token;
          Exit;
        end;
        Continue;
      end
      else if Keyword = 'exit' then
      begin
        if Token.Next = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart + Token.SourceLength);
          Exit;
        end;
        if Token.Next.TokenKind <> token_semicolon then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart);
          Exit;
        end;
        Item := InsertCodeUnitBefore(BeforeUnit);
        Item.Opcode := code_return;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := Token.Next.SourceStart - Token.SourceStart + Token.Next.SourceLength;
        Item.SourceContext := SourceContext;
        Token := Token.Next.Next;
        if (StatementEnd <> nil) and (Depth = 0) then
        begin
          StatementEnd^ := Token;
          Exit;
        end;
        Continue;
      end
      else if (Keyword = '#include') or (Keyword = '#insert') then
      begin
        if Token.Next = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart + Token.SourceLength);
          Exit;
        end;
        if Token.Next.TokenKind <> token_string_literal then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart);
          Exit;
        end;
        if not Assigned(IncludeResolver) then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Exit;
        end;
        InsertSource := Keyword = '#insert';
        Included := TCodeAnalyzerEC.Create;
        IntValue := IncludeResolver(SourceContext, Token.Next.Text, InsertSource, IncludedContext, Included);
        if (IntValue = 2) or (IntValue = 3) then
        begin
          Included.Free;
          Result := FormatScriptError(0, Token.Next.SourceStart);
          Exit;
        end;
        if IntValue = 0 then
        begin
          Text := Included.ValidateDelimiters;
          if Text <> '' then
          begin
            Included.Free;
            Result := FormatScriptError(0, Token.Next.SourceStart);
            Exit;
          end;
          Result := CompileBlock(Included, IncludedContext, IncludeResolver, Included.First, BeforeUnit,
            nil, nil, nil, nil);
          if Result <> '' then
          begin
            Included.Free;
            Exit;
          end;
        end;
        Included.Free;
        Token := Token.Next.Next;
        Continue;
      end
      else if Keyword = 'function' then
      begin
        if Token.Next = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart + Token.SourceLength);
          Exit;
        end;
        if (Token.Next.TokenKind <> token_unquoted_text) or not IsNonIntegerScriptText(Token.Next.Text) or
          (Token.Next.Next = nil) then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart);
          Exit;
        end;
        if (Token.Next.Next.TokenKind <> token_open_paren) or (Token.Next.Next.Next = nil) then
        begin
          Result := FormatScriptError(0, Token.Next.Next.SourceStart);
          Exit;
        end;
        Value := LocalVar.Add(Token.Next.Text, value_script_function);
        Definition := Value.AsFunction;
        Definition.Parent := Self;
        Next := Token.Next.Next.Next;
        while (Next <> nil) and (Next.TokenKind = token_unquoted_text) and IsNonIntegerScriptText(Next.Text) do
        begin
          Keyword := LowerCase(AnsiString(Next.Text));
          if (Keyword = 'unknown') or (Keyword = 'int') or (Keyword = 'dword') or
            (Keyword = 'float') or (Keyword = 'str') or (Keyword = 'ref') or (Keyword = 'array') then
            Next := Next.Next
          else Keyword := 'unknown';
          if (Next = nil) or (Next.TokenKind <> token_unquoted_text) or not IsNonIntegerScriptText(Next.Text) then Break;
          Value := nil;
          if Keyword = 'unknown' then Value := Definition.LocalVar.Add(Next.Text, value_empty)
          else if Keyword = 'int' then Value := Definition.LocalVar.Add(Next.Text, value_int32)
          else if Keyword = 'dword' then Value := Definition.LocalVar.Add(Next.Text, value_uint32)
          else if Keyword = 'float' then Value := Definition.LocalVar.Add(Next.Text, value_float64)
          else if Keyword = 'str' then Value := Definition.LocalVar.Add(Next.Text, value_string)
          else if Keyword = 'ref' then Value := Definition.LocalVar.Add(Next.Text, value_reference)
          else if Keyword = 'array' then Value := Definition.LocalVar.Add(Next.Text, value_array);
          Next := Next.Next;
          if Next = nil then
          begin
            Result := FormatScriptError(0, Analyzer.Last.SourceStart + Analyzer.Last.SourceLength);
            Exit;
          end;
          if (Keyword <> 'ref') and (Next.TokenKind = token_assign) then
          begin
            if Next.Next = nil then
            begin
              Result := FormatScriptError(0, Analyzer.Last.SourceStart + Analyzer.Last.SourceLength);
              Exit;
            end;
            Next := Next.Next;
            if TryReadFloatLiteral(Next, FloatValue) then Value.AsFloat := FloatValue
            else if TryReadDwordLiteral(Next, DwordValue) then Value.AsDword := DwordValue
            else if TryReadIntegerLiteral(Next, IntValue) then Value.AsInteger := IntValue
            else if TryReadStringLiteral(Next, Text) then Value.AsString := Text
            else
            begin
              Result := FormatScriptError(0, Next.SourceStart);
              Exit;
            end;
          end;
          if (Next = nil) or (Next.TokenKind <> token_comma) then Break;
          Next := Next.Next;
        end;
        if (Next = nil) or (Next.TokenKind <> token_close_paren) then
        begin
          Result := FormatScriptError(0, Token.Next.Next.Next.SourceStart);
          Exit;
        end;
        Token := Next.Next;
        if Token = nil then
        begin
          Result := FormatScriptError(0, Next.SourceStart);
          Exit;
        end;
        if (Token.TokenKind <> token_open_brace) or (Token.Next = nil) then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Exit;
        end;
        ParameterCount := Definition.LocalVar.Count;
        Definition.LocalVar.Add('funBaseVarCount', value_int32).AsInteger := ParameterCount;
        Definition.LocalVar.Add('result', value_reference);
        Next := nil;
        Result := Definition.Compile(Analyzer, SourceContext, IncludeResolver, Token.Next, @Next);
        if Result <> '' then Exit;
        if Next = nil then
        begin
          Result := FormatScriptError(0, Analyzer.Last.SourceStart + Analyzer.Last.SourceLength);
          Exit;
        end;
        if Next.TokenKind <> token_close_brace then
        begin
          Result := FormatScriptError(0, Next.SourceStart);
          Exit;
        end;
        Token := Next.Next;
        Continue;
      end
      else if Keyword = 'class' then
      begin
        if Token.Next = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart + Token.SourceLength);
          Exit;
        end;
        if (Token.Next.TokenKind <> token_unquoted_text) or not IsNonIntegerScriptText(Token.Next.Text) then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart);
          Exit;
        end;
        if Token.Next.Next = nil then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart + Token.Next.SourceLength);
          Exit;
        end;
        Value := LocalVar.Add(Token.Next.Text, value_script_function);
        Definition := Value.AsFunction;
        Definition.Parent := Self;
        Definition.IsClassDefinition := True;
        Definition.Name := Token.Next.Text;
        Token := Token.Next.Next;
        if Token.TokenKind = token_colon then
        begin
          Token := Token.Next;
          while True do
          begin
            if Token.TokenKind <> token_unquoted_text then Break;
            BaseValue := LocalVar.GetVarNE(Token.Text);
            if (BaseValue = nil) or (BaseValue.ValueKind <> value_script_function) then
            begin
              Result := FormatScriptError(0, Token.SourceStart);
              Exit;
            end;
            Definition.LocalVar.Add(Token.Text, value_script_function).AsFunction.CopyFrom(BaseValue.AsFunction);
            Token := Token.Next;
            if Token.TokenKind <> token_comma then Break;
            Token := Token.Next;
          end;
        end;
        if Token.TokenKind <> token_open_brace then
        begin
          Result := FormatScriptError(0, Token.SourceStart);
          Exit;
        end;
        Next := nil;
        Result := Definition.Compile(Analyzer, SourceContext, IncludeResolver, Token.Next, @Next);
        if Result <> '' then Exit;
        if Next = nil then
        begin
          Result := FormatScriptError(0, Analyzer.Last.SourceStart + Analyzer.Last.SourceLength);
          Exit;
        end;
        if Next.TokenKind <> token_close_brace then
        begin
          Result := FormatScriptError(0, Next.SourceStart);
          Exit;
        end;
        Token := Next.Next;
        Continue;
      end
      else if Keyword = 'try' then
      begin
        if Token.Next = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart + Token.SourceLength);
          Exit;
        end;
        if Token.Next.TokenKind <> token_open_brace then
        begin
          Result := FormatScriptError(0, Token.Next.SourceStart);
          Exit;
        end;
        LoopStart := InsertCodeUnitBefore(BeforeUnit);
        LoopStart.Opcode := code_push_handler;
        LoopStart.SourceStart := Token.SourceStart;
        LoopStart.SourceLength := 0;
        LoopStart.SourceContext := SourceContext;
        Result := CompileBlock(Analyzer, SourceContext, IncludeResolver, Token.Next, BeforeUnit,
          NextToken, @Token, nil, nil);
        if Result <> '' then Exit;
        Item := InsertCodeUnitBefore(BeforeUnit);
        Item.Opcode := code_pop_handler;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := 0;
        Item.SourceContext := SourceContext;
        if Token = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart + Token.SourceLength);
          Exit;
        end;
        if Token.TokenKind <> token_unquoted_text then
        begin
          Result := FormatScriptError(1001, Token.SourceStart);
          Exit;
        end;
        if (Token.Text <> 'catch') and (Token.Text <> 'finally') then
        begin
          Result := FormatScriptError(1001, Token.SourceStart);
          Exit;
        end;
        if Token.Next = nil then
        begin
          Result := FormatScriptError(1001, Token.SourceStart + Token.SourceLength);
          Exit;
        end;
        if Token.Text = 'catch' then IntValue := 0
        else IntValue := 1;
        Token := Token.Next;
        Value := nil;
        if Token.TokenKind = token_open_paren then
        begin
          if Token.Next = nil then
          begin
            Result := FormatScriptError(1001, Token.SourceStart + Token.SourceLength);
            Exit;
          end;
          Token := Token.Next;
          if Token.TokenKind <> token_unquoted_text then
          begin
            Result := FormatScriptError(1001, Token.SourceStart);
            Exit;
          end;
          Value := LocalVar.Add(Token.Text, value_empty);
          if Token.Next = nil then
          begin
            Result := FormatScriptError(1001, Token.SourceStart + Token.SourceLength);
            Exit;
          end;
          Token := Token.Next;
          if Token.TokenKind <> token_close_paren then
          begin
            Result := FormatScriptError(1001, Token.SourceStart);
            Exit;
          end;
          if Token.Next = nil then
          begin
            Result := FormatScriptError(1001, Token.SourceStart + Token.SourceLength);
            Exit;
          end;
          Token := Token.Next;
        end;
        if Token.TokenKind <> token_open_brace then
        begin
          Result := FormatScriptError(1001, Token.SourceStart);
          Exit;
        end;
        EndLabel := InsertCodeUnitBefore(BeforeUnit);
        EndLabel.Opcode := code_label;
        EndLabel.SourceStart := 0;
        EndLabel.SourceLength := 0;
        EndLabel.SourceContext := SourceContext;
        if IntValue = 0 then
        begin
          Item := InsertCodeUnitBefore(EndLabel);
          Item.Opcode := code_jump;
          Item.SourceStart := Token.SourceStart;
          Item.SourceLength := 0;
          Item.SourceContext := SourceContext;
          Item.Target := EndLabel;
        end;
        Item := InsertCodeUnitBefore(EndLabel);
        Item.Opcode := code_label;
        Item.SourceStart := 0;
        Item.SourceLength := 0;
        Item.SourceContext := SourceContext;
        LoopStart.Target := Item;
        Item.ExceptionVar := Value;
        Item := EndLabel;
        if IntValue = 1 then
        begin
          Item := InsertCodeUnitBefore(Item);
          Item.Opcode := code_throw;
          Item.SourceStart := Token.SourceStart;
          Item.SourceLength := 0;
          Item.SourceContext := SourceContext;
        end;
        Result := CompileBlock(Analyzer, SourceContext, IncludeResolver, Token, Item,
          NextToken, @Token, nil, nil);
        if Result <> '' then Exit;
        if (StatementEnd <> nil) and (Depth = 0) then
        begin
          StatementEnd^ := Token;
          Exit;
        end;
        Continue;
      end
      else if Keyword = 'throw' then
      begin
        if Token.Next = nil then
        begin
          Result := FormatScriptError(0, Token.SourceStart + Token.SourceLength);
          Exit;
        end;
        if Token.Next.TokenKind = token_semicolon then
        begin
          Item := InsertCodeUnitBefore(BeforeUnit);
          Item.Opcode := code_throw;
          Item.SourceStart := Token.SourceStart;
          Item.SourceLength := Token.Next.SourceStart - Token.SourceStart + Token.Next.SourceLength;
          Item.SourceContext := SourceContext;
          Token := Token.Next.Next;
        end
        else
        begin
          Item := InsertCodeUnitBefore(BeforeUnit);
          Item.Opcode := code_throw;
          Item.SourceStart := Token.SourceStart;
          Item.SourceLength := Token.Next.SourceStart - Token.SourceStart + Token.Next.SourceLength;
          Item.SourceContext := SourceContext;
          Item.Expression := TExpressionEC.Create;
          Result := Item.Expression.Compile(Analyzer, Token.Next, nil, @Next);
          if Result <> '' then Exit;
          if Next = nil then
          begin
            Result := FormatScriptError(0, Token.SourceStart);
            Exit;
          end;
          if Next.TokenKind <> token_semicolon then
          begin
            Result := FormatScriptError(0, Next.SourceStart);
            Exit;
          end;
          Token := Next.Next;
          Item.SourceLength := Next.SourceStart - Item.SourceStart + Next.SourceLength;
        end;
        if (StatementEnd <> nil) and (Depth = 0) then
        begin
          StatementEnd^ := Token;
          Exit;
        end;
        Continue;
      end
      else
      begin
        Item := InsertCodeUnitBefore(BeforeUnit);
        Item.Opcode := code_evaluate;
        Item.Expression := TExpressionEC.Create;
        Item.SourceStart := Token.SourceStart;
        Item.SourceLength := 0;
        Item.SourceContext := SourceContext;
        Result := Item.Expression.Compile(Analyzer, Token, nil, @Next);
        if Result <> '' then Exit;
        if Next = nil then
        begin
          Result := FormatScriptError(0, Analyzer.Last.SourceStart + Analyzer.Last.SourceLength);
          Exit;
        end;
        if Next.TokenKind <> token_semicolon then
        begin
          Result := FormatScriptError(0, Next.SourceStart);
          Exit;
        end;
        Item.SourceLength := Next.SourceStart + Next.SourceLength - Item.SourceStart;
        if (StatementEnd <> nil) and (Depth = 0) then
        begin
          StatementEnd^ := Next.Next;
          Exit;
        end;
        Token := Next.Next;
        Continue;
      end;
    end
    else if Token.TokenKind = token_open_brace then Inc(Depth)
    else if Token.TokenKind = token_close_brace then
    begin
      Dec(Depth);
      if (StatementEnd <> nil) and (Depth = 0) then
      begin
        StatementEnd^ := Token.Next;
        Exit;
      end;
      if Depth = -1 then
      begin
        if NextToken <> nil then NextToken^ := Token;
        Exit;
      end;
    end
    else
    begin
      Result := FormatScriptError(0, Token.SourceStart);
      Exit;
    end;
    if Token = nil then Exit;
    Token := Token.Next;
  end;
end;
{ @end $7ADE58 }

{ @routine $7AFD64 TCodeEC_LinkAll }
procedure TCodeEC.LinkAll(Scope: TVarArrayEC; OnlyUnlinked: Boolean);
var
  Item: TCodeUnitEC;
  i: Integer;
begin
  Item := First;
  while Item <> nil do
  begin
    if Item.Expression <> nil then Item.Expression.Link(Scope, OnlyUnlinked);
    Item := Item.Next;
  end;
  for i := 0 to LocalVar.Count - 1 do
  begin
    with LocalVar[i] do
    begin
      if (Kind = value_script_function) and (GetFunction <> nil) then
        GetFunction.LinkAll(Scope, OnlyUnlinked)
      else if Kind = value_class then
      begin
        if GetClass <> nil then GetClass.LinkAll(Scope, OnlyUnlinked);
      end;
    end;
  end;
end;
{ @end $7AFD64 }

{ @routine $7AFE0C TCodeEC_LinkLocalScopes }
procedure TCodeEC.LinkLocalScopes;
var
  i: Integer;
begin
  for i := 0 to LocalVar.Count - 1 do
  begin
    with LocalVar[i] do
    begin
      if (Kind = value_script_function) and
        (FunctionValue <> nil) and
        FunctionValue.IsClassDefinition then
        FunctionValue.LinkLocalScopes;
    end;
  end;
  LinkAll(LocalVar, False);
end;
{ @end $7AFE0C }

{ @routine $7AFE5C SetScriptStepCallback }
procedure SetScriptStepCallback(Callback: TScriptStepCallback; Interval: Integer);
begin
  ScriptStepCallback := Callback;
  ScriptStepInterval := Interval;
end;
{ @end $7AFE5C }

{ @routine $7AFE68 TCodeEC_Run }
procedure TCodeEC.Run(Process: TCodeProcessEC);
var
  Item: TCodeUnitEC;
  Handler: PCodeExceptionHandler;
  Pending: PVarEC;
  Caught: TVarEC;
  Steps, TotalSteps: Integer;
begin
  ScriptCallTracePosition := 0;
  ScriptCallTraceCount := 0;
  LinkAll(LocalVar, False);
  Caught := nil;
  Item := First;
  Steps := 0;
  TotalSteps := 0;
  while Item <> nil do
  begin
    Inc(Steps);
    if (Steps > ScriptStepInterval) and (ScriptStepInterval > 0) then
    begin
      Inc(TotalSteps, ScriptStepInterval);
      Dec(Steps, ScriptStepInterval);
      if Assigned(ScriptStepCallback) then ScriptStepCallback(TotalSteps);
    end;
    if Item.Opcode = code_evaluate then
    begin
      try
        Item.Expression.Evaluate(Process, Self, nil);
      except
        raise;
      end;
    end
    else if Item.Opcode = code_jump then
    begin
      Item := Item.Target;
      Continue;
    end
    else if Item.Opcode = code_jump_if_false then
    begin
      try
        Item.Expression.Evaluate(Process, Self, nil);
      except
        raise;
      end;
      if not Item.Expression.GetResult.IsTrue then
      begin
        Item := Item.Target;
        Continue;
      end;
    end
    else if Item.Opcode = code_return then
    begin
      while True do
      begin
        Handler := Process.GetHandler;
        if (Handler = nil) or (Handler.Code <> Self) then Break;
        Process.PopHandler;
      end;
      Break;
    end
    else if Item.Opcode = code_push_handler then Process.PushHandler(Self, Item.Target)
    else if Item.Opcode = code_pop_handler then Process.PopHandler
    else if Item.Opcode = code_throw then
    begin
      if Item.Expression <> nil then
      begin
        Item.Expression.Evaluate(Process, Self, nil);
        Process.PushException(Item.Expression.GetResult);
      end
      else if Caught <> nil then
      begin
        Process.PushException(Caught);
        Caught := nil;
      end;
    end;
    Pending := Process.GetException;
    if Pending <> nil then
    begin
      Handler := Process.GetHandler;
      if Handler <> nil then
      begin
        if Handler.Code <> Self then Break;
        Item := Handler.Handler;
        Caught := Pending^;
        Pending^ := nil;
        if Item.ExceptionVar <> nil then Item.ExceptionVar.Assume(Caught, False);
        Process.PopHandler;
        Process.PopException;
        Continue;
      end
      else Process.RaiseUnhandledExceptions;
    end;
    Item := Item.Next;
  end;
  if Caught <> nil then Caught.Free;
  ScriptCallTracePosition := 0;
  ScriptCallTraceCount := 0;
end;
{ @end $7AFE68 }

{ @routine $7B00BC TCodeEC_RunDebug }
procedure TCodeEC.RunDebug(Process: TCodeProcessEC; DebugContext: TScriptDebugState);
var
  Item: TCodeUnitEC;
  Events: array[0..1] of Dword;
  WaitResult: Dword;
  Handler: PCodeExceptionHandler;
  Pending: PVarEC;
  Caught: TVarEC;
begin
  ScriptCallTracePosition := 0;
  ScriptCallTraceCount := 0;
  LinkAll(LocalVar, False);
  Caught := nil;
  Events[0] := DebugContext.StopEvent;
  Events[1] := DebugContext.ResumeEvent;
  Item := First;
  while Item <> nil do
  begin
    WaitResult := WaitForSingleObject(DebugContext.StopEvent, 0);
    if (WaitResult = WAIT_FAILED) or (WaitResult = WAIT_OBJECT_0) or
      (WaitResult = WAIT_ABANDONED_0) then Break;
    if (DebugContext.Paused and (Item.SourceLength > 0)) or Item.Breakpoint then
    begin
      DebugContext.CurrentUnit := Item;
      ResetEvent(DebugContext.ResumeEvent);
      WaitResult := WaitForMultipleObjects(Length(Events), @Events, False, INFINITE);
      if (WaitResult = WAIT_FAILED) or (WaitResult = WAIT_OBJECT_0) or
        ((WaitResult >= WAIT_ABANDONED_0) and (WaitResult < WAIT_ABANDONED_0 + Length(Events))) then Break;
      DebugContext.CurrentCode := Self;
      if DebugContext.StepMode = 1 then DebugContext.Paused := True;
    end;
    if Item.Opcode = code_evaluate then
    begin
      try
        Item.Expression.Evaluate(Process, Self, DebugContext);
      except
        raise;
      end;
    end
    else if Item.Opcode = code_jump then
    begin
      Item := Item.Target;
      Continue;
    end
    else if Item.Opcode = code_jump_if_false then
    begin
      try
        Item.Expression.Evaluate(Process, Self, DebugContext);
      except
        raise;
      end;
      if not Item.Expression.GetResult.IsTrue then
      begin
        Item := Item.Target;
        Continue;
      end;
    end
    else if Item.Opcode = code_return then
    begin
      while True do
      begin
        Handler := Process.GetHandler;
        if (Handler = nil) or (Handler.Code <> Self) then Break;
        Process.PopHandler;
      end;
      Break;
    end
    else if Item.Opcode = code_push_handler then Process.PushHandler(Self, Item.Target)
    else if Item.Opcode = code_pop_handler then Process.PopHandler
    else if Item.Opcode = code_throw then
    begin
      if Item.Expression <> nil then
      begin
        Item.Expression.Evaluate(Process, Self, nil);
        Process.PushException(Item.Expression.GetResult);
      end
      else if Caught <> nil then
      begin
        Process.PushException(Caught);
        Caught := nil;
      end;
    end;
    Pending := Process.GetException;
    if Pending <> nil then
    begin
      Handler := Process.GetHandler;
      if Handler <> nil then
      begin
        if Handler.Code <> Self then Break;
        Item := Handler.Handler;
        Caught := Pending^;
        Pending^ := nil;
        if Item.ExceptionVar <> nil then Item.ExceptionVar.Assume(Caught, False);
        Process.PopHandler;
        Process.PopException;
        Continue;
      end
      else Break;
    end;
    if (DebugContext.StepMode = 2) and (DebugContext.CurrentCode = Self) then
      DebugContext.Paused := True;
    Item := Item.Next;
  end;
  if ((DebugContext.StepMode = 2) or (DebugContext.StepMode = 3)) and
    (DebugContext.CurrentCode = Self) then DebugContext.Paused := True;
  if Caught <> nil then Caught.Free;
  ScriptCallTracePosition := 0;
  ScriptCallTraceCount := 0;
end;
{ @end $7B00BC }

{ @routine $7B03A0 EF_Min }
procedure EF_Min(av: array of TVarEC; code: TCodeEC);
var
  i, Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].Assume(av[1], False);
  for i := 2 to Count - 1 do
  begin
    if (av[0].ValueKind = value_string) and (av[i].ValueKind in [value_int32, value_uint32, value_float64]) then
      av[0].ConvertToKind(av[i].ValueKind)
    else if (av[i].ValueKind = value_float64) and (av[0].ValueKind in [value_int32, value_uint32]) then begin
       av[0].ConvertToKind(av[i].ValueKind);
    end;
    if av[0].GreaterThan(av[i]) then av[0].Assume(av[i], False);
  end;
end;
{ @end $7B03A0 }

{ @routine $7B0458 EF_Max }
procedure EF_Max(av: array of TVarEC; code: TCodeEC);
var
  i, Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].Assume(av[1], False);
  for i := 2 to Count - 1 do
  begin
    if (av[0].ValueKind = value_string) and (av[i].ValueKind in [value_int32, value_uint32, value_float64]) then
      av[0].ConvertToKind(av[i].ValueKind)
    else if (av[i].ValueKind = value_float64) and (av[0].ValueKind in [value_int32, value_uint32]) then begin
       av[0].ConvertToKind(av[i].ValueKind);
    end;
    if av[0].LessThan(av[i]) then av[0].Assume(av[i], False);
  end;
end;
{ @end $7B0458 }

{ @routine $7B0538 EF_NewArray }
procedure EF_NewArray(av: array of TVarEC; code: TCodeEC);
var
  i, Count: Integer;
  Dimensions: array of Integer;
begin
  Count := High(av) + 1;
  av[0].ResetKind(value_array);
  if Count < 2 then Exit;
  Dec(Count);
  SetLength(Dimensions, Count);
  for i := 0 to Count - 1 do
  begin
    if (av[i + 1].ValueKind <> value_int32) or (av[i + 1].AsInteger < 1) then
    begin
      Dimensions := nil;
      Exit;
    end;
    Dimensions[i] := av[i + 1].AsInteger;
  end;
  av[0].CreateArray(Dimensions);
  Dimensions := nil;
end;
{ @end $7B0538 }

{ @routine $7B0634 EF_ArrayChange }
procedure EF_ArrayChange(av: array of TVarEC; code: TCodeEC);
var
  Dimension: Integer;
begin
  if High(av) < 2 then Exit;
  Dimension := 0;
  if High(av) >= 3 then Dimension := av[3].AsInteger;
  av[1].ResizeArray(av[2].AsInteger, Dimension);
end;
{ @end $7B0634 }

{ @routine $7B0680 EF_Free }
procedure EF_Free(av: array of TVarEC; code: TCodeEC);
var
  Count, i: Integer;
begin
  Count := High(av) + 1 - 1;
  if Count < 1 then Exit;
  av[0].Assume(av[1], False);
  for i := 0 to Count - 1 do av[i + 1].FreeArray;
end;
{ @end $7B0680 }

{ @routine $7B06D0 EF_Count }
procedure EF_Count(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1 - 1;
  if Count < 1 then Exit;
  if av[1].ValueKind = value_array then av[0].AsInteger := av[1].AsArray.Count;
  if av[1].ValueKind = value_string then av[0].AsInteger := Length(av[1].AsString);
end;
{ @end $7B06D0 }

{ @routine $7B076C EF_Copy }
procedure EF_Copy(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1 - 1;
  if Count < 2 then Exit;
  av[1].ResetKind(av[2].ValueKind);
  av[1].Assume(av[2], True);
end;
{ @end $7B076C }

{ @routine $7B07BC EF_Abs }
procedure EF_Abs(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  if av[1].ValueKind = value_int32 then av[0].AsInteger := Abs(av[1].AsInteger)
  else av[0].AsFloat := Abs(av[1].AsFloat);
end;
{ @end $7B07BC }

{ @routine $7B0820 EF_ArcTan }
procedure EF_ArcTan(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsFloat := ArcTan(av[1].AsFloat);
end;
{ @end $7B0820 }

{ @routine $7B086C EF_Exp }
procedure EF_Exp(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsFloat := Exp(av[1].AsFloat);
end;
{ @end $7B086C }

{ @routine $7B08B8 EF_Ln }
procedure EF_Ln(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsFloat := Ln(av[1].AsFloat);
end;
{ @end $7B08B8 }

{ @routine $7B0904 EF_Round }
procedure EF_Round(av: array of TVarEC; code: TCodeEC);
var
  Count, Step: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  if Count >= 3 then Step := av[2].AsInteger else Step := 1;
  if av[1].ValueKind = value_float64 then av[0].AsInteger := Integer(Round(av[1].AsFloat / Step)) * Step
  else av[0].AsInteger := Integer(Round(av[1].AsInteger / Step)) * Step;
end;
{ @end $7B0904 }

{ @routine $7B09A0 EF_Sin }
procedure EF_Sin(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsFloat := Sin(av[1].AsFloat);
end;
{ @end $7B09A0 }

{ @routine $7B09EC EF_Cos }
procedure EF_Cos(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsFloat := Cos(av[1].AsFloat);
end;
{ @end $7B09EC }

{ @routine $7B0A38 EF_Sqr }
procedure EF_Sqr(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  if av[1].ValueKind = value_int32 then av[0].AsInteger := av[1].AsInteger * av[1].AsInteger
  else av[0].AsFloat := Sqr(av[1].AsFloat);
end;
{ @end $7B0A38 }

{ @routine $7B0AA8 EF_Sqrt }
procedure EF_Sqrt(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsFloat := Sqrt(av[1].AsFloat);
end;
{ @end $7B0AA8 }

{ @routine $7B0AF4 EF_Frac }
procedure EF_Frac(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsFloat := Frac(av[1].AsFloat);
end;
{ @end $7B0AF4 }

{ @routine $7B0B40 EF_Int }
procedure EF_Int(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsInteger := Trunc(av[1].AsFloat);
end;
{ @end $7B0B40 }

{ @routine $7B0B80 EF_Ord }
procedure EF_Ord(av: array of TVarEC; code: TCodeEC);
var
  Text: WideString;
begin
  if High(av) < 1 then Exit;
  Text := av[1].AsString;
  if Length(Text) > 0 then av[0].AsInteger := Ord(Text[1]);
end;
{ @end $7B0B80 }

{ @routine $7B0BF8 EF_Rnd }
procedure EF_Rnd(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsInteger := Random(av[1].AsInteger);
end;
{ @end $7B0BF8 }

{ @routine $7B0C38 EF_Randomize }
procedure EF_Randomize(av: array of TVarEC; code: TCodeEC);
begin
  Randomize;
end;
{ @end $7B0C38 }

{ @routine $7B0C5C EF_RandSeed }
procedure EF_RandSeed(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 1 then Exit;
  av[0].AsInteger := RandSeed;
  if Count >= 2 then RandSeed := av[1].AsInteger;
end;
{ @end $7B0C5C }

{ @routine $7B0CA8 EF_SubStr }
procedure EF_SubStr(av: array of TVarEC; code: TCodeEC);
var
  Count, Start, Size, TextLength: Integer;
begin
  Count := High(av) + 1;
  if Count < 3 then Exit;
  TextLength := Length(av[1].AsString);
  Start := av[2].AsInteger;
  if Count >= 4 then Size := av[3].AsInteger else Size := 1999999999;
  if (Start < 0) or (Start >= TextLength) then
  begin
    av[0].AsString := '';
    Exit;
  end;
  if Start + Size > TextLength then Size := TextLength - Start;
  av[0].AsString := Copy(av[1].AsString, Start + 1, Size);
end;
{ @end $7B0CA8 }

{ @routine $7B0D8C EF_FindSubStr }
procedure EF_FindSubStr(av: array of TVarEC; code: TCodeEC);
var
  Start, TextLength, SearchLength: Integer;
  Text, Search: WideString;
begin
  if High(av) < 2 then Exit;
  Text := av[1].AsString;
  Search := av[2].AsString;
  Start := 0;
  if High(av) >= 3 then Start := av[3].AsInteger;
  TextLength := Length(Text);
  SearchLength := Length(Search);
  if TextLength - Start < SearchLength then
  begin
    av[0].AsInteger := -1;
    Exit;
  end;
  if (TextLength < 1) and (SearchLength < 1) then
  begin
    av[0].AsInteger := -1;
    Exit;
  end;
  while Start <= TextLength - SearchLength do
  begin
    if CompareMem(Pointer(PAnsiChar(Text) + Start * SizeOf(WideChar)), PWideChar(Search), SearchLength * 2) then
    begin
      av[0].AsInteger := Start;
      Exit;
    end;
    Inc(Start);
  end;
  av[0].AsInteger := -1;
end;
{ @end $7B0D8C }

{ @routine $7B0EA8 EF_Trim }
procedure EF_Trim(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsString := TrimScriptString(av[1].AsString);
end;
{ @end $7B0EA8 }

{ @routine $7B0F24 EF_ToAnsi }
procedure EF_ToAnsi(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsString := av[1].AsString;
  av[0].PackAnsiString;
end;
{ @end $7B0F24 }

{ @routine $7B0F98 EF_ToUnicode }
procedure EF_ToUnicode(av: array of TVarEC; code: TCodeEC);
var
  Count: Integer;
begin
  Count := High(av) + 1;
  if Count < 2 then Exit;
  av[0].AsString := av[1].AsString;
  av[0].UnpackAnsiString;
end;
{ @end $7B0F98 }

{ @routine $7B100C EF_LowerCase }
procedure EF_LowerCase(av: array of TVarEC; code: TCodeEC);
var
  Text: WideString;
  AnsiText: AnsiString;
  Start, Count: Integer;
begin
  if High(av) < 1 then Exit;
  Text := av[1].AsString;
  Start := 0;
  if High(av) >= 2 then Start := av[2].AsInteger;
  if High(av) >= 3 then Count := av[3].AsInteger else Count := Length(Text) - Start;
  if (Start < 0) or (Start + Count > Length(Text)) or (Count < 1) then
  begin
    av[0].AsString := Text;
    Exit;
  end;
  if GetVersion < $80000000 then
  begin
    CharLowerBuffW(PWideChar(Text) + Start, Count);
    av[0].AsString := Text;
  end
  else
  begin
    AnsiText := Text;
    CharLowerBuffA(PAnsiChar(Cardinal(PAnsiChar(AnsiText)) + Cardinal(Start)), Count);
    av[0].AsString := AnsiText;
  end;
end;
{ @end $7B100C }

{ @routine $7B1138 EF_UpperCase }
procedure EF_UpperCase(av: array of TVarEC; code: TCodeEC);
var
  Text: WideString;
  AnsiText: AnsiString;
  Start, Count: Integer;
begin
  if High(av) < 1 then Exit;
  Text := av[1].AsString;
  Start := 0;
  if High(av) >= 2 then Start := av[2].AsInteger;
  if High(av) >= 3 then Count := av[3].AsInteger else Count := Length(Text) - Start;
  if (Start < 0) or (Start + Count > Length(Text)) or (Count < 1) then
  begin
    av[0].AsString := Text;
    Exit;
  end;
  if GetVersion < $80000000 then
  begin
    CharUpperBuffW(PWideChar(Text) + Start, Count);
    av[0].AsString := Text;
  end
  else
  begin
    AnsiText := Text;
    // Native ANSI fallback lowercases even for UpperCase.
    CharLowerBuffA(PAnsiChar(Cardinal(PAnsiChar(AnsiText)) + Cardinal(Start)), Count);
    av[0].AsString := AnsiText;
  end;
end;
{ @end $7B1138 }

{ @routine $7B1264 EF_LoadLibrary }
procedure EF_LoadLibrary(av: array of TVarEC; code: TCodeEC);
begin
  if High(av) <> 1 then Exit;
  av[0].AsDword := LoadLibraryW(PWideChar(av[1].AsString));
end;
{ @end $7B1264 }

{ @routine $7B12D8 EF_FreeLibrary }
procedure EF_FreeLibrary(av: array of TVarEC; code: TCodeEC);
begin
  if High(av) <> 1 then Exit;
  av[0].AsInteger := Integer(FreeLibrary(av[1].AsDword));
end;
{ @end $7B12D8 }

{ @routine $7B1314 TVarEC_SetLibrarySignature }
procedure TVarEC.SetLibrarySignature(Signature: array of Dword);
var
  i, Last: Integer;
begin
  Last := High(Signature);
  SetLength(LibraryFunData, Last + 1);
  for i := 0 to Last do LibraryFunData[i] := Signature[i];
end;
{ @end $7B1314 }

{ @routine $7B1374 EF_LibraryFunction }
procedure EF_LibraryFunction(av: array of TVarEC; code: TCodeEC);
var
  i: Integer;
  Proc: Pointer;
  KindName: WideString;
begin
  if High(av) < 3 then Exit;
  Proc := GetProcAddress(av[1].AsDword, PAnsiChar(AnsiString(av[3].AsString)));
  if Proc = nil then
  begin
    av[0].AsInteger := 0;
    Exit;
  end;
  av[0].ConvertToKind(value_library_function);
  SetLength(av[0].LibraryFunData, 2 + High(av) - 3);
  if av[2].AsString = 'int' then av[0].LibraryFunData[0] := 1
  else if av[2].AsString = 'dword' then av[0].LibraryFunData[0] := 2
  else if av[2].AsString = 'float' then av[0].LibraryFunData[0] := 3
  else if av[2].AsString = 'str' then av[0].LibraryFunData[0] := 4
  else av[0].LibraryFunData[0] := 0;
  av[0].LibraryFunData[1] := Dword(Proc);
  for i := 0 to High(av) - 3 - 1 do
  begin
    KindName := av[4 + i].AsString;
    if KindName = 'int' then av[0].LibraryFunData[2 + i] := 1
    else if KindName = 'dword' then av[0].LibraryFunData[2 + i] := 2
    else if KindName = 'float' then av[0].LibraryFunData[2 + i] := 3
    else if KindName = 'str' then av[0].LibraryFunData[2 + i] := 4
    else if KindName = 'ref' then av[0].LibraryFunData[2 + i] := 5
    else if KindName = 'code' then av[0].LibraryFunData[2 + i] := 6
    else raise ExceptionExpressionEC.Create('LibraryFunction. Unknown type');
  end;
end;
{ @end $7B1374 }

{ @routine $7B1684 EF_New }
procedure EF_New(av: array of TVarEC; code: TCodeEC);
var
  Found: TVarEC;
  Definition, Instance: TCodeEC;
begin
  if High(av) <> 1 then Exit;
  if code = nil then Exit;
  while (code <> nil) and (code.Parent <> nil) do code := code.Parent;
  Found := code.LocalVar.NamedItems[av[1].AsString];
  if Found.ValueKind = value_script_function then
  begin
    Definition := Found.AsFunction;
    if not Definition.IsClassDefinition then Exit;
    Instance := TCodeEC.Create;
    Instance.CopyFromFast(Definition);
    Instance.LinkLocalScopes;
    av[0].AsClass := Instance;
  end;
end;
{ @end $7B1684 }

{ @routine $7B1748 EF_Delete }
procedure EF_Delete(av: array of TVarEC; code: TCodeEC);
begin
  if High(av) <> 1 then Exit;
  if av[1].ValueKind = value_class then
  begin
    av[1].AsClass.Free;
    av[1].ResetKind(value_empty);
  end;
end;
{ @end $7B1748 }

{ @routine $7B1790 RegisterExpressionBuiltins }
procedure RegisterExpressionBuiltins(Scope: TVarArrayEC);
begin
  Scope.Add('pi', value_float64).AsFloat := Pi;
  Scope.Add('min', value_host_function).AsExternFun := @EF_Min;
  Scope.Add('max', value_host_function).AsExternFun := @EF_Max;
  Scope.Add('newarray', value_host_function).AsExternFun := @EF_NewArray;
  Scope.Add('arraychange', value_host_function).AsExternFun := @EF_ArrayChange;
  Scope.Add('free', value_host_function).AsExternFun := @EF_Free;
  Scope.Add('count', value_host_function).AsExternFun := @EF_Count;
  Scope.Add('copy', value_host_function).AsExternFun := @EF_Copy;
  Scope.Add('abs', value_host_function).AsExternFun := @EF_Abs;
  Scope.Add('arctan', value_host_function).AsExternFun := @EF_ArcTan;
  Scope.Add('exp', value_host_function).AsExternFun := @EF_Exp;
  Scope.Add('ln', value_host_function).AsExternFun := @EF_Ln;
  Scope.Add('round', value_host_function).AsExternFun := @EF_Round;
  Scope.Add('sin', value_host_function).AsExternFun := @EF_Sin;
  Scope.Add('cos', value_host_function).AsExternFun := @EF_Cos;
  Scope.Add('sqr', value_host_function).AsExternFun := @EF_Sqr;
  Scope.Add('sqrt', value_host_function).AsExternFun := @EF_Sqrt;
  Scope.Add('frac', value_host_function).AsExternFun := @EF_Frac;
  Scope.Add('int', value_host_function).AsExternFun := @EF_Int;
  Scope.Add('ord', value_host_function).AsExternFun := @EF_Ord;
  Scope.Add('rnd', value_host_function).AsExternFun := @EF_Rnd;
  Scope.Add('randomize', value_host_function).AsExternFun := @EF_Randomize;
  Scope.Add('randseed', value_host_function).AsExternFun := @EF_RandSeed;
  Scope.Add('substr', value_host_function).AsExternFun := @EF_SubStr;
  Scope.Add('findsubstr', value_host_function).AsExternFun := @EF_FindSubStr;
  Scope.Add('trim', value_host_function).AsExternFun := @EF_Trim;
  Scope.Add('toansi', value_host_function).AsExternFun := @EF_ToAnsi;
  Scope.Add('tounicode', value_host_function).AsExternFun := @EF_ToUnicode;
  Scope.Add('lowercase', value_host_function).AsExternFun := @EF_LowerCase;
  Scope.Add('uppercase', value_host_function).AsExternFun := @EF_UpperCase;
  Scope.Add('loadlibrary', value_host_function).AsExternFun := @EF_LoadLibrary;
  Scope.Add('freelibrary', value_host_function).AsExternFun := @EF_FreeLibrary;
  Scope.Add('libraryfunction', value_host_function).AsExternFun := @EF_LibraryFunction;
  Scope.Add('new', value_host_function).AsExternFun := @EF_New;
  Scope.Add('delete', value_host_function).AsExternFun := @EF_Delete;
end;
{ @end $7B1790 }

end.
