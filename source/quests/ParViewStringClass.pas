unit ParViewStringClass;

interface

uses EC_Buf, EC_Struct, TextFieldClass;

type
  TParViewString = class(TObjectEx) // @size 0x10
  public
    MinValue: Integer; // @offset 0x04
    MaxValue: Integer; // @offset 0x08
    Text: TTextField; // @offset 0x0C

    constructor Create(Value: WideString); // @addr 0x004CBE10
    destructor Destroy; override; // @addr 0x004CBEA0
    procedure LoadFromReader(Reader: TBufEC); // @addr 0x004CBED4
  end;

implementation

{ @routine $4CBE10 TParViewString_Create }
constructor TParViewString.Create(Value: WideString);
begin
  inherited Create;
  Text := TTextField.Create;
  Text.Text := Value;
end;
{ @end $4CBE10 }

{ @routine $4CBEA0 TParViewString_Destroy }
destructor TParViewString.Destroy;
begin
  Text.Free;
  Text := nil;
  inherited Destroy;
end;
{ @end $4CBEA0 }

{ @routine $4CBED4 TParViewString_LoadFromReader }
procedure TParViewString.LoadFromReader(Reader: TBufEC);
begin
  MinValue := Reader.GetInt32;
  MaxValue := Reader.GetInt32;
  Text.LoadTextLinesFromReader(Reader);
end;
{ @end $4CBED4 }

end.
