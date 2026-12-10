unit SE_StarsField;

interface

uses Classes, EC_BlockPar, EC_Struct, GI_MessageLoop, GI_SimpleImage, GI_InfiniteImage, SE_Space, Types;

type
  TStarsFieldSE = class(TObjectSE) // @size $58

  public
    ImagePath: WideString; // @offset $4C
    InfiniteImage: TInfiniteImageGI; // @offset $50
    StaticImage: TSimpleImageGI; // @offset $54
    procedure AttachToSpace(ASpace: TSpaceSE); override; // @addr $7721B4
    procedure DetachFromSpace; override; // @addr $7722A8
    procedure LoadTemplate(Block: TBlockParEC); override; // @addr $7722F0
    procedure QueueImageLoad(PendingLoads: TList; Owner: TObjectGI); override; // @addr $772360
  end;

implementation

uses GI_Main, GlobalsV, GI_Image;
{ @routine $7721B4 TStarsFieldSE_AttachToSpace }
procedure TStarsFieldSE.AttachToSpace(ASpace: TSpaceSE);
begin
  if IsAttachedToSpace then Exit;
  inherited AttachToSpace(ASpace);
  if StaticBackground then
  begin
    StaticImage := TSimpleImageGI.Create(Space.MapPanel);
    StaticImage.SetDepthByName(DepthExpression);
    StaticImage.World := False;
    StaticImage.KindX := image_x_tile_left;
    StaticImage.KindY := image_y_tile_top;
    StaticImage.Pos := Classes.Point(-Space.MapPanel.OriginPoint.X, -Space.MapPanel.OriginPoint.Y);
    StaticImage.ObjectSize := Classes.Point(Space.MapPanel.ClientSize.X, Space.MapPanel.ClientSize.Y);
    StaticImage.SetImagePath(ImagePath);
  end
  else
  begin
    InfiniteImage := TInfiniteImageGI.Create(Space.MapPanel);
    InfiniteImage.SetDepthByName(DepthExpression);
    InfiniteImage.World := True;
    InfiniteImage.SetImagePath(ImagePath);
  end;
end;
{ @end $7721B4 }

{ @routine $7722A8 TStarsFieldSE_DetachFromSpace }
procedure TStarsFieldSE.DetachFromSpace;
begin
  if not IsAttachedToSpace then Exit;
  if InfiniteImage <> nil then
  begin
    Space.MapPanel.FreeOwnedChild(InfiniteImage);
    InfiniteImage := nil;
  end;
  if StaticImage <> nil then
  begin
    Space.MapPanel.FreeOwnedChild(StaticImage);
    StaticImage := nil;
  end;
  inherited DetachFromSpace;
end;
{ @end $7722A8 }

{ @routine $7722F0 TStarsFieldSE_LoadTemplate }
procedure TStarsFieldSE.LoadTemplate(Block: TBlockParEC);
begin
  inherited LoadTemplate(Block);
  ImagePath := Block.GetParam('Image');
end;
{ @end $7722F0 }

{ @routine $772360 TStarsFieldSE_QueueImageLoad }
procedure TStarsFieldSE.QueueImageLoad(PendingLoads: TList; Owner: TObjectGI);
begin
  if StaticBackground then
    with TSimpleImageGI.Create(Owner) do
    begin
      SetImagePath(Self.ImagePath);
      QueueImageLoad(PendingLoads);
      Free;
    end
  else
    with TInfiniteImageGI.Create(Owner) do
    begin
      SetImagePath(Self.ImagePath);
      QueueImageLoad(PendingLoads);
      Free;
    end;
end;
{ @end $772360 }

end.
