unit SE_BGObj;

interface

uses Classes, EC_BlockPar, EC_Struct, GI_MessageLoop, GI_Image, SE_Space, Types;

type
  TBGObjSE = class(TObjectSE) // @size $58

  public
    ImagePath: WideString; // @offset $4C
    Radius: Single; // @offset $50 Loaded but not used by this scene unit.
    Image: TImageGI; // @offset $54
    procedure AttachToSpace(ASpace: TSpaceSE); override; // @addr $7716D8
    procedure DetachFromSpace; override; // @addr $77175C
    procedure SetPosition(APosition: TPointF); override; // @addr $771788
    procedure LoadTemplate(Block: TBlockParEC); override; // @addr $7717CC
    procedure QueueImageLoad(PendingLoads: TList; Owner: TObjectGI); override; // @addr $77187C
  end;

implementation

uses EC_Str, GI_Main;
{ @routine $7716D8 TBGObjSE_AttachToSpace }
procedure TBGObjSE.AttachToSpace(ASpace: TSpaceSE);
begin
  if IsAttachedToSpace then Exit;
  inherited AttachToSpace(ASpace);
  Image := TImageGI.Create(Space.MapPanel);
  Image.World := True;
  Image.SetDepthByName(DepthExpression);
  Image.Pos := TruncatePointF(Position);
  Image.ImageSourcePath := ImagePath;
  Image.ObjectSize := Image.GetContentSize;
end;
{ @end $7716D8 }

{ @routine $77175C TBGObjSE_DetachFromSpace }
procedure TBGObjSE.DetachFromSpace;
begin
  if not IsAttachedToSpace then Exit;
  Space.MapPanel.FreeOwnedChild(Image);
  Image := nil;
  inherited DetachFromSpace;
end;
{ @end $77175C }

{ @routine $771788 TBGObjSE_SetPosition }
procedure TBGObjSE.SetPosition(APosition: TPointF);
begin
  inherited SetPosition(APosition);
  if IsAttachedToSpace then Image.Pos := TruncatePointF(APosition);
end;
{ @end $771788 }

{ @routine $7717CC TBGObjSE_LoadTemplate }
procedure TBGObjSE.LoadTemplate(Block: TBlockParEC);
begin
  inherited LoadTemplate(Block);
  ImagePath := Block.GetParam('Image');
  Radius := ExtractDigitsToIntW(Block.GetParam('Radius'));
end;
{ @end $7717CC }

{ @routine $77187C TBGObjSE_QueueImageLoad }
procedure TBGObjSE.QueueImageLoad(PendingLoads: TList; Owner: TObjectGI);
begin
  with TImageGI.Create(Owner) do
  begin
    SetImagePath(Self.ImagePath);
    QueueImageLoad(PendingLoads);
    Free;
  end;
end;
{ @end $77187C }

end.
