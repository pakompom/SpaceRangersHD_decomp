unit GI_PSWeapon14Vertix;
// Native animation palette resources; this effect uses the shared GAI control.

interface

type
  TGAISet = array[0..0] of WideString;

var
  Weapon14AnimationPaths: array of TGAISet; // @addr $81B15C
procedure LoadWeapon14AnimationPaths; // @addr $4E0674

{$IFDEF DECOMP_METADATA}
type
  TWeapon14AnimationPaths = array of TGAISet;
{$ENDIF}

implementation

// @unit-initialization $80682C
// @unit-finalization $4E07E4

uses GR_Main, SysUtils, Math, EC_BlockPar, EC_Str, Globals;

{ @routine $4E0674 LoadWeapon14AnimationPaths }
procedure LoadWeapon14AnimationPaths;
var
  Block, PaletteBlock: TBlockParEC;
  Index, BlockCount, Count: Integer;
  Text: WideString;
begin
  Block := GameDataConfig.GetBlockByPath('SE.Weapon.13.Palettes');
  BlockCount := Block.GetBlockCount;
  Count := 0;
  for Index := 0 to BlockCount - 1 do
    Count := Math.Max(Count, ExtractDigitsToIntW(Block.GetBlockNameByIndex(Index)) + 1);
  SetLength(Weapon14AnimationPaths, Count);
  for Index := 0 to Count - 1 do
  begin
    Text := IntToStr(Index);
    if Block.CountBlocks(Text) = 0 then Continue;
    PaletteBlock := Block.GetBlockByPath(Text);
    if PaletteBlock.CountParams('GAI') > 0 then
      Weapon14AnimationPaths[Index][0] := PaletteBlock.GetParam('GAI');
  end;
end;
{ @end $4E0674 }

end.
