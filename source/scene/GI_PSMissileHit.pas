unit GI_PSMissileHit;
// Native animation palette resources; this effect uses the shared GAI control.

interface

type
  TGAISet = array[0..0] of WideString;

var
  MissileHitAnimationPaths: array of TGAISet; // @addr $81B128
procedure LoadMissileHitAnimationPaths; // @addr $4DBBE0

{$IFDEF DECOMP_METADATA}
type
  TMissileHitAnimationPaths = array of TGAISet;
{$ENDIF}

implementation

// @unit-initialization $80680C
// @unit-finalization $4DBD60

uses GR_Main, SysUtils, Math, EC_BlockPar, EC_Str, Globals;

{ @routine $4DBBE0 LoadMissileHitAnimationPaths }
procedure LoadMissileHitAnimationPaths;
var
  Block, PaletteBlock: TBlockParEC;
  Index, BlockCount, Count: Integer;
  Text: WideString;
begin
  Block := GameDataConfig.GetBlockByPath('SE.Weapon.MissileHit.Palettes');
  BlockCount := Block.GetBlockCount;
  Count := 0;
  for Index := 0 to BlockCount - 1 do
    Count := Math.Max(Count, ExtractDigitsToIntW(Block.GetBlockNameByIndex(Index)) + 1);
  SetLength(MissileHitAnimationPaths, Count);
  for Index := 0 to Count - 1 do
  begin
    Text := IntToStr(Index);
    if Block.CountBlocks(Text) = 0 then Continue;
    PaletteBlock := Block.GetBlockByPath(Text);
    if PaletteBlock.CountParams('GAI') > 0 then
      MissileHitAnimationPaths[Index][0] := PaletteBlock.GetParam('GAI');
  end;
end;
{ @end $4DBBE0 }

end.
