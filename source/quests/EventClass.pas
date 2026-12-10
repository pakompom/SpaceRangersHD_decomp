unit EventClass;

interface

uses EC_Struct, TextFieldClass;

type
  TEvent = class(TObjectEx) // @size 0x14
  public
    Text: TTextField; // @offset 0x04
    Picture: TTextField; // @offset 0x08
    Music: TTextField; // @offset 0x0C
    Sound: TTextField; // @offset 0x10

    constructor Create; // @addr 0x004CAA50
    destructor Destroy; override; // @addr 0x004CAAE8
    procedure ClearTextFields; // @addr 0x004CAB44
    procedure Assign(Source: TEvent); // @addr 0x004CAB78 @note "Trims the copied text."
  end;

implementation

uses EC_Str;

{ @routine $4CAA50 TEvent_Create }
constructor TEvent.Create;
begin
  inherited Create;
  Text := TTextField.Create;
  Text.ClearText;
  Picture := TTextField.Create;
  Picture.ClearText;
  Music := TTextField.Create;
  Music.ClearText;
  Sound := TTextField.Create;
  Sound.ClearText;
end;
{ @end $4CAA50 }

{ @routine $4CAAE8 TEvent_Destroy }
destructor TEvent.Destroy;
begin
  Text.Free;
  Text := nil;
  Picture.Free;
  Picture := nil;
  Music.Free;
  Music := nil;
  Sound.Free;
  Sound := nil;
  inherited Destroy;
end;
{ @end $4CAAE8 }

{ @routine $4CAB44 TEvent_ClearTextFields }
procedure TEvent.ClearTextFields;
begin
  Text.Text := '';
  Picture.Text := '';
  Music.Text := '';
  Sound.Text := '';
end;
{ @end $4CAB44 }

{ @routine $4CAB78 TEvent_Assign }
procedure TEvent.Assign(Source: TEvent);
begin
  Text.Text := TrimWideString(Source.Text.Text);
  Picture.Text := TrimWideString(Source.Picture.Text);
  Music.Text := TrimWideString(Source.Music.Text);
  Sound.Text := TrimWideString(Source.Sound.Text);
end;
{ @end $4CAB78 }

end.
