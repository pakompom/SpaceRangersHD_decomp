unit BlockParException;

interface

uses SysUtils;

type
  EBlockPar = class(Exception) // @size $10
    Reportable: Boolean; // @offset $0C
  public
    constructor Create(Message: AnsiString; AReportable: Boolean); // @addr $4BC918
    function IsReportable: Boolean; // @addr $4BC998 @note "False suppresses the reporting flag in ExceptionInfo."
  end;

implementation

{ @routine $4BC918 EBlockPar_Create }
constructor EBlockPar.Create(Message: AnsiString; AReportable: Boolean);
begin
  inherited Create(Message);
  Reportable := AReportable;
end;
{ @end $4BC918 }

{ @routine $4BC998 EBlockPar_IsReportable }
function EBlockPar.IsReportable: Boolean;
begin Result := Reportable end;
{ @end $4BC998 }

end.
