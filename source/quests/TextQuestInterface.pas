unit TextQuestInterface;

interface

uses EC_Struct;

type
  {$Z4}
  TQuestOutcome = (quest_outcome_none = 0, quest_outcome_failure = 1, quest_outcome_success = 2,
    quest_outcome_death = 3); // @size 0x04

  TTextQuestInterface = class(TObjectEx) // @size 0x04
  public
    procedure ShowText(Text: WideString); virtual; // @addr 0x004CA708 @slot 0x00
    procedure ShowPicture(Name: WideString); virtual; // @addr 0x004CA730 @slot 0x04
    procedure PlayMusic(Name: WideString); virtual; // @addr 0x004CA758 @slot 0x08
    procedure PlaySound(Name: WideString); virtual; // @addr 0x004CA780 @slot 0x0C
    procedure ShowParameters(Text: WideString); virtual; // @addr 0x004CA7A8 @slot 0x10
    procedure AddContinueAction; virtual; // @addr 0x004CA7D0 @slot 0x14
    procedure AddSuccessAction; virtual; // @addr 0x004CA7D4 @slot 0x18
    procedure AddDeathAction; virtual; // @addr 0x004CA7D8 @slot 0x1C
    procedure AddFailureAction; virtual; // @addr 0x004CA7DC @slot 0x20
    procedure AddPathAction(Text: WideString; PathId: Integer); virtual; // @addr 0x004CA7E0 @slot 0x24
    procedure AddDisabledPath(Text: WideString); virtual; // @addr 0x004CA808 @slot 0x28
    procedure AddPathContinueAction(PathId: Integer); virtual; // @addr 0x004CA830 @slot 0x2C
    procedure AddLocationContinueAction(LocationId: Integer); virtual; // @addr 0x004CA834 @slot 0x30
    procedure AdvanceDays(Days: Integer); virtual; // @addr 0x004CA838 @slot 0x34
    constructor Create; // @addr 0x004CA6D8
    destructor Destroy; override; // @addr 0x004CA6F8
  end;

implementation

{ @routine $4CA6D8 TTextQuestInterface_Create }
constructor TTextQuestInterface.Create;
begin
end;
{ @end $4CA6D8 }

{ @routine $4CA6F8 TTextQuestInterface_Destroy }
destructor TTextQuestInterface.Destroy;
begin
end;
{ @end $4CA6F8 }

{ @routine $4CA708 TTextQuestInterface_ShowText }
procedure TTextQuestInterface.ShowText(Text: WideString);
begin
end;
{ @end $4CA708 }

{ @routine $4CA730 TTextQuestInterface_ShowPicture }
procedure TTextQuestInterface.ShowPicture(Name: WideString);
begin
end;
{ @end $4CA730 }

{ @routine $4CA758 TTextQuestInterface_PlayMusic }
procedure TTextQuestInterface.PlayMusic(Name: WideString);
begin
end;
{ @end $4CA758 }

{ @routine $4CA780 TTextQuestInterface_PlaySound }
procedure TTextQuestInterface.PlaySound(Name: WideString);
begin
end;
{ @end $4CA780 }

{ @routine $4CA7A8 TTextQuestInterface_ShowParameters }
procedure TTextQuestInterface.ShowParameters(Text: WideString);
begin
end;
{ @end $4CA7A8 }

{ @routine $4CA7D0 TTextQuestInterface_AddContinueAction }
procedure TTextQuestInterface.AddContinueAction;
begin
end;
{ @end $4CA7D0 }

{ @routine $4CA7D4 TTextQuestInterface_AddSuccessAction }
procedure TTextQuestInterface.AddSuccessAction;
begin
end;
{ @end $4CA7D4 }

{ @routine $4CA7D8 TTextQuestInterface_AddDeathAction }
procedure TTextQuestInterface.AddDeathAction;
begin
end;
{ @end $4CA7D8 }

{ @routine $4CA7DC TTextQuestInterface_AddFailureAction }
procedure TTextQuestInterface.AddFailureAction;
begin
end;
{ @end $4CA7DC }

{ @routine $4CA7E0 TTextQuestInterface_AddPathAction }
procedure TTextQuestInterface.AddPathAction(Text: WideString; PathId: Integer);
begin
end;
{ @end $4CA7E0 }

{ @routine $4CA808 TTextQuestInterface_AddDisabledPath }
procedure TTextQuestInterface.AddDisabledPath(Text: WideString);
begin
end;
{ @end $4CA808 }

{ @routine $4CA830 TTextQuestInterface_AddPathContinueAction }
procedure TTextQuestInterface.AddPathContinueAction(PathId: Integer);
begin
end;
{ @end $4CA830 }

{ @routine $4CA834 TTextQuestInterface_AddLocationContinueAction }
procedure TTextQuestInterface.AddLocationContinueAction(LocationId: Integer);
begin
end;
{ @end $4CA834 }

{ @routine $4CA838 TTextQuestInterface_AdvanceDays }
procedure TTextQuestInterface.AdvanceDays(Days: Integer);
begin
end;
{ @end $4CA838 }

end.
