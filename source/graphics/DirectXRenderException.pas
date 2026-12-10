unit DirectXRenderException;

interface

uses SysUtils;

type
  EDirectXRender = class(Exception) // @size $10
  public
    ErrorCode: Integer; // @offset $0C
    constructor Create(Message: AnsiString); // @addr $472F30
    constructor CreateCode(Message: AnsiString; Code: Integer); // @addr $472FA4
  end;

implementation

uses GR_Main;

{ @routine $472F30 EDirectXRender_Create }
constructor EDirectXRender.Create(Message: AnsiString);
begin
  inherited Create(Message);
end;
{ @end $472F30 }

{ @routine $472FA4 EDirectXRender_CreateCode }
constructor EDirectXRender.CreateCode(Message: AnsiString; Code: Integer);
begin
  inherited Create(Message + ' = ' + Direct3DErrorText(Code));
  ErrorCode := Code;
end;
{ @end $472FA4 }

end.
