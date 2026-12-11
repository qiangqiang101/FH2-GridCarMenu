"""Builds xaml/A_CarSelectBarnFinds.xaml (Barn Finds) from the game's original A_CarSelectBarnFinds.xaml.

usage: python gen_barnfinds.py <original A_CarSelectBarnFinds.xaml> <output>

Barn Finds laid out as GridCarMenu's car page: the title, a 360 px info panel (the maker's logo, PI and drivetrain, the
performance bars or stats, and the current status where the car page has the price), an 8 px gap and the three-row grid
of the car page's tiles (name, year and maker, picture, the car's type and PI). A tile follows the car's barn-find state
as the game's carousel did: not found yet (0, 1) "Not discovered" and the barn-find badge, no details, found (2) the car's silhouette,
restored (3) "Ready" and a tick, collected (4) the garage icon.
The page's visual states name the info panel's parts (MainCanvas, ManufacturerIcon, PIDisplay..., CarMake..., LargeThumb):
those names are kept (CarMake / CarName / CarYear / CarBucket / LargeThumb in a hidden panel: the tiles show them).
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gen_designs import RESOURCES as DESIGN_RESOURCES, once  # noqa: E402

# the designs page's grid style and empty tile, for a 305 px column (the car page's)
RESOURCES_GRID = DESIGN_RESOURCES[DESIGN_RESOURCES.index('            <Style x:Key="GCM_Style_DesignEmptyTile"'):
                                  DESIGN_RESOURCES.index('            <DataTemplate x:Key="GCM_DataTemplate_DesignTile">')]
RESOURCES_GRID += DESIGN_RESOURCES[DESIGN_RESOURCES.index('            <Style x:Key="GCM_Style_DesignGrid"'):]
for old, new in (("GCM_Style_DesignEmptyTile", "GCM_Style_BarnEmptyTile"),
                 ("GCM_DataTemplate_DesignTile", "GCM_DataTemplate_BarnTile"),
                 ("GCM_Style_DesignGrid", "GCM_Style_BarnGrid"),
                 ('ItemWidth="298" ItemHeight="232"', 'ItemWidth="305" ItemHeight="232"'),
                 ('Padding="298,0,0,0"', 'Padding="305,0,0,0"')):
    assert old in RESOURCES_GRID, old
    RESOURCES_GRID = RESOURCES_GRID.replace(old, new)
# the select / deselect stories (the designs tile's)
STORIES = DESIGN_RESOURCES[DESIGN_RESOURCES.index('                <DataTemplate.Resources>'):
                           DESIGN_RESOURCES.index('                </DataTemplate.Resources>') + len('                </DataTemplate.Resources>\n')]
SELECT_TRIGGER = DESIGN_RESOURCES[DESIGN_RESOURCES.index('                    <DataTrigger Binding="{Binding (Selector.IsSelected)'):
                                  DESIGN_RESOURCES.index('                </DataTemplate.Triggers>')]

TILE = '''            <DataTemplate x:Key="GCM_DataTemplate_BarnTile">
''' + STORIES + '''                <Canvas x:Name="OuterContainer" Width="289" Height="223" Margin="27,4,0,5" HorizontalAlignment="Left" VerticalAlignment="Top">
                    <Grid x:Name="ScaledContainer" Width="289" Height="223" RenderTransformOrigin="0.5,0.5" local:ZPanel.ZOffset="0">
                        <Grid.RenderTransform>
                            <TransformGroup><ScaleTransform/><SkewTransform/><RotateTransform/><TranslateTransform/></TransformGroup>
                        </Grid.RenderTransform>
                        <local:FZMaterial Style="{StaticResource A_Style_FZMaterial_Tile_Background}" />
                        <Grid>
                            <Grid.RowDefinitions>
                                <RowDefinition Height="Auto" />
                                <RowDefinition Height="Auto" />
                                <RowDefinition Height="*" />
                                <RowDefinition Height="34" />
                            </Grid.RowDefinitions>
                            <!-- as the car page's tile: the name, the year and maker -->
                            <local:FZTextBlock x:Name="TileName" Grid.Row="0" Text="{Binding DisplayName, Converter={StaticResource A_StringToUpper}}"
                                               Style="{StaticResource A_Style_FZTextBlock_Heading_Small}" Color="{StaticResource A_Color_Tile_Text}"
                                               TextTrimming="CharacterEllipsis" Width="265" TextAlignment="Center" HorizontalAlignment="Center" Margin="12,4,12,0" />
                            <StackPanel x:Name="TileYearMake" Grid.Row="1" Orientation="Horizontal" HorizontalAlignment="Center" Margin="0,-8,0,0">
                                <local:FZTextBlock Text="{Binding Year}" Style="{StaticResource A_Style_FZTextBlock_Heading_Small}" FontSize="23" Color="{StaticResource GCM_Color_SubText}" />
                                <local:FZTextBlock Text="{Binding MakeName, Converter={StaticResource A_StringToUpper}}" Style="{StaticResource A_Style_FZTextBlock_Heading_Small}" FontSize="23"
                                                   Color="{StaticResource GCM_Color_SubText}" MaxWidth="200" Stretch="Uniform" StretchDirection="DownOnly" Margin="7,0,0,0" />
                            </StackPanel>
                            <Grid Grid.Row="2">
                                <local:FZMaterial x:Name="TilePicture" ImageSource="{Binding SmallThumbnail}" Margin="8,0,8,2" MaxHeight="128" HorizontalAlignment="Center"
                                                  Width="{Binding ActualHeight, RelativeSource={RelativeSource Self}, Converter={StaticResource A_Converter_CarThumb_Ratio}}" />
                                <!-- not found yet: the game's barn-find badge -->
                                <local:FZMaterial x:Name="TileUnknown" ImageSource="/ForzaUI;component/Textures/Data_Bound/Anthem/Icons/BarnFind_Undiscovered.png"
                                                  Stretch="Uniform" MaxHeight="110" Margin="0,4,0,8" Visibility="Collapsed" />
                                <!-- restored: "Ready" and a tick; collected: the garage icon (the car page's status icons' place) -->
                                <StackPanel HorizontalAlignment="Right" VerticalAlignment="Bottom" Orientation="Horizontal" Margin="0,0,6,3">
                                    <local:FZTextBlock x:Name="TileReady" Style="{StaticResource A_Style_FZTextBlock_AnthemB}" Text="{local:Loc BarnFind.IDS_CarState_IconReady}"
                                                       FontSize="22" Color="{DynamicResource A_Color_LightGreyText}" VerticalAlignment="Center" Margin="0,0,4,0" Visibility="Collapsed" />
                                    <local:FZMaterial x:Name="TileTick" ImageSource="/ForzaUI;component/Textures/Data_Bound/Anthem/Icons/BarnFind_Tick.png"
                                                      Stretch="Uniform" Width="24" Height="24" Visibility="Collapsed" />
                                    <local:FZMaterial x:Name="TileGarage" ImageSource="/ForzaUI;component/Textures/Anthem/A_Garage.png"
                                                      Style="{StaticResource A_Style_FZMaterial_CarSelectCarouselItem_StatusIcon}" Visibility="Collapsed" />
                                </StackPanel>
                            </Grid>
                            <!-- the car's type and PI, as the car page's bar -->
                            <Grid Grid.Row="3">
                                <local:FZMaterial x:Name="TileBarBack" Color="{StaticResource GCM_Color_Bar}" />
                                <Grid x:Name="TileBar">
                                    <local:FZTextBlock Text="{Binding CarBucket, Converter={StaticResource A_StringToUpper}}" Style="{StaticResource A_Style_FZTextBlock_Heading_Small}"
                                                       FontSize="21" Color="{StaticResource A_Color_Header_Text}" Stretch="Uniform" StretchDirection="DownOnly" MaxWidth="160"
                                                       HorizontalAlignment="Left" VerticalAlignment="Center" Margin="10,0,0,0" />
                                    <Control Style="{StaticResource A_Style_Control_PIDisplay_Mini}" HorizontalAlignment="Right" VerticalAlignment="Center" Margin="0,0,8,0">
                                        <Control.LayoutTransform><ScaleTransform ScaleX="0.78" ScaleY="0.78" /></Control.LayoutTransform>
                                    </Control>
                                </Grid>
                            </Grid>
                            <!-- not found yet: "Not discovered" (the game's words for it) under the badge, as the car page's All Cars
                                 button has its title under its icon -->
                            <local:FZTextBlock x:Name="TileLocked" Grid.Row="3" Text="{local:Loc BarnFind.IDS_CarState_Locked}" Visibility="Collapsed"
                                               Style="{StaticResource A_Style_FZTextBlock_Heading_Small}" Color="{StaticResource A_Color_Tile_Text}"
                                               HorizontalAlignment="Center" VerticalAlignment="Center" Margin="12,0,12,4" />
                        </Grid>
                        <Border x:Name="FocusHighlight" Opacity="0" BorderThickness="5" IsHitTestVisible="False">
                            <Border.BorderBrush><SolidColorBrush Color="{StaticResource A_Color_TileSelected_Background}" /></Border.BorderBrush>
                        </Border>
                    </Grid>
                </Canvas>
                <DataTemplate.Triggers>
''' + SELECT_TRIGGER + '''                    <!-- the barn-find states (the game's carousel item's): 0, 1 not found yet; 2 found; 3 restored; 4 collected -->
                    <DataTrigger Binding="{Binding BarnFindState}" Value="0">
                        <Setter TargetName="TileName" Property="Visibility" Value="Collapsed" />
                        <Setter TargetName="TileYearMake" Property="Visibility" Value="Collapsed" />
                        <Setter TargetName="TilePicture" Property="Visibility" Value="Collapsed" />
                        <Setter TargetName="TileUnknown" Property="Visibility" Value="Visible" />
                        <Setter TargetName="TileBar" Property="Visibility" Value="Hidden" />
                        <Setter TargetName="TileBarBack" Property="Visibility" Value="Hidden" />
                        <Setter TargetName="TileLocked" Property="Visibility" Value="Visible" />
                    </DataTrigger>
                    <DataTrigger Binding="{Binding BarnFindState}" Value="1">
                        <Setter TargetName="TileName" Property="Visibility" Value="Collapsed" />
                        <Setter TargetName="TileYearMake" Property="Visibility" Value="Collapsed" />
                        <Setter TargetName="TilePicture" Property="Visibility" Value="Collapsed" />
                        <Setter TargetName="TileUnknown" Property="Visibility" Value="Visible" />
                        <Setter TargetName="TileBar" Property="Visibility" Value="Hidden" />
                        <Setter TargetName="TileBarBack" Property="Visibility" Value="Hidden" />
                        <Setter TargetName="TileLocked" Property="Visibility" Value="Visible" />
                    </DataTrigger>
                    <DataTrigger Binding="{Binding BarnFindState}" Value="2">
                        <Setter TargetName="TilePicture" Property="Color" Value="{StaticResource A_Color_Silhouette}" />
                    </DataTrigger>
                    <DataTrigger Binding="{Binding BarnFindState}" Value="3">
                        <Setter TargetName="TileReady" Property="Visibility" Value="Visible" />
                        <Setter TargetName="TileTick" Property="Visibility" Value="Visible" />
                    </DataTrigger>
                    <DataTrigger Binding="{Binding BarnFindState}" Value="4">
                        <Setter TargetName="TileGarage" Property="Visibility" Value="Visible" />
                    </DataTrigger>
                </DataTemplate.Triggers>
            </DataTemplate>
'''

RESOURCES = '''
            <!-- ==== GridCarMenu: Barn Finds as the car page's grid ==== -->
            <Color x:Key="GCM_Color_Bar">#FF1B2A36</Color>
            <Color x:Key="GCM_Color_SubText">#FF6A747D</Color>
''' + RESOURCES_GRID
# the tile before the grid style that uses it
RESOURCES = RESOURCES.replace('            <Style x:Key="GCM_Style_BarnGrid"', TILE + '            <Style x:Key="GCM_Style_BarnGrid"', 1)

FRAME = '''        <Border x:Name="Frame" Style="{StaticResource A_Style_Border_ScenePadding}">
            <Grid Style="{StaticResource A_Style_FrameworkElement_ScreenTilt}">
                <Grid Style="{StaticResource A_Style_FrameworkElement_DefaultTransition_0}">
                    <StackPanel Margin="0, 24, 0, 0">
                        <ContentControl x:Name="TitleBlock" Style="{StaticResource A_Style_ContentControl_ScreenTitleBlock}"
                                        Content="{Binding Title}" Tag="{Binding SubTitle}" HorizontalAlignment="Left" VerticalAlignment="Top" />
                        <Grid Margin="0, 12, 0, 0" Height="720">
                            <Grid.ColumnDefinitions>
                                <ColumnDefinition Width="360" />
                                <ColumnDefinition Width="8" />
                                <ColumnDefinition />
                            </Grid.ColumnDefinitions>

                            <!-- the info panel's frosted glass shows the tiles sliding under it (as the car page's) -->
                            <local:FZMaterialGlassCapture Grid.Column="0" Panel.ZIndex="5" />

                            <!-- MainCanvas: a car not found yet empties it (the page's visual states) -->
                            <Grid x:Name="MainCanvas" Panel.ZIndex="10" Grid.Column="0" DataContext="{Binding SelectedItem, ElementName=List}">
                            <Grid x:Name="CentreContent" VerticalAlignment="Top" Margin="0,12,0,0" Height="696">
                                <Grid x:Name="LeftPanel">
                                    <local:FZMaterial Style="{StaticResource A_Style_FZMaterial_GlassPanel_Background}" />
                                    <DockPanel LastChildFill="True">
                                        <!-- the current status, where the car page has the price -->
                                        <Grid DockPanel.Dock="Bottom" Height="150">
                                            <local:FZMaterial VerticalAlignment="Top" Style="{StaticResource A_Style_FZMaterial_Panel_Divider}" Height="2" />
                                            <StackPanel VerticalAlignment="Center" Margin="10,0,10,16">
                                                <local:FZTextBlock Style="{StaticResource A_Style_FZTextBlock_CurrentRestoreDetails}" Text="{local:Loc BarnFind.IDS_Label_CurrentTask}" />
                                                <local:FZTextBlock x:Name="CurrentTaskValue" Style="{StaticResource A_Style_FZTextBlock_CurrentRestoreDetails}"
                                                                   Text="{Binding CurrentTask, RelativeSource={RelativeSource AncestorType={x:Type Page}}}" Color="{StaticResource A_Color_DescriptionText}" />
                                            </StackPanel>
                                        </Grid>

                                        <!-- the maker's logo (the barn-find badge for a car not found yet) -->
                                        <Grid DockPanel.Dock="Top" Height="150">
                                            <local:FZMaterial x:Name="ManufacturerIcon" ImageSource="{Binding ManufacturerIcon, FallbackValue={StaticResource A_ImageSource_UnknownIcon}}"
                                                              Width="260" Height="120" Stretch="Uniform" Margin="0,15" />
                                            <local:FZMaterial VerticalAlignment="Bottom" Style="{StaticResource A_Style_FZMaterial_Panel_Divider}" Height="2" />
                                        </Grid>

                                        <Grid x:Name="RightPanel">
                                            <Grid.RowDefinitions>
                                                <RowDefinition Height="115" />
                                                <RowDefinition Height="{StaticResource A_GridLength_DividerSize}" />
                                                <RowDefinition />
                                            </Grid.RowDefinitions>
{PI_ROW}
                                            <Grid Grid.Row="1">
                                                <local:FZMaterial Style="{StaticResource A_Style_FZMaterial_Panel_Divider}" />
                                            </Grid>
{STATS}
                                        </Grid>
                                    </DockPanel>
                                </Grid>

                                <!-- The big picture panel is gone (the tiles show the car); its parts stay, hidden: the page's visual states name them -->
                                <Grid x:Name="CentrePanel" Visibility="Collapsed" Width="0" Height="0">
                                    <local:FZMaterial x:Name="LargeThumb" ImageSource="{Binding BigThumbnail}" />
                                    <local:FZTextBlock x:Name="CarMake" Text="{Binding MakeName}" />
                                    <local:FZTextBlock x:Name="CarName" Text="{Binding DisplayName}" />
                                    <local:FZTextBlock x:Name="CarYear" Text="{Binding Year}" />
                                    <local:FZTextBlock x:Name="CarBucket" Text="{Binding CarBucket}" />
                                </Grid>
                            </Grid>
                            </Grid>

                            <Grid Grid.Column="2" KeyboardNavigation.DirectionalNavigation="Contained">
                                <local:ItemsSelector x:Name="List" Style="{StaticResource GCM_Style_BarnGrid}" ItemsSource="{Binding Collection}"
                                                     Tag="{StaticResource A_ControlTemplate_Control_CarSelectBarnFindsCarouselItem}" />
                            </Grid>
                        </Grid>
                    </StackPanel>
                </Grid>
            </Grid>
        </Border>
'''


def block(text, start, end_marker):
    """From the line holding `start` to the end of the element (its closing tag `end_marker` at the same indent)."""
    a = text.index(start)
    a = text.rindex("\n", 0, a) + 1
    indent = text[a:text.index("<", a)]
    b = text.index("\n" + indent + end_marker, a) + len("\n" + indent + end_marker)
    b = text.index("\n", b) + 1
    return text[a:b]


def reindent(text, spaces):
    lines = text.splitlines(keepends=True)
    cur = min(len(l) - len(l.lstrip(" ")) for l in lines if l.strip())
    return "".join((" " * spaces + l[cur:]) if l.strip() else l for l in lines)


if __name__ == "__main__":
    src = Path(sys.argv[1]).read_text(encoding="utf-8-sig").replace("\r\n", "\n").replace("\t", "    ")
    out = src
    # the original right panel's PI / drivetrain row and its performance bars and stats (the visual states name their parts)
    rp = block(out, '<Grid x:Name="RightPanel"', "</Grid>")
    pi_row = rp[rp.index("                                <Grid>\n                                    <Grid.ColumnDefinitions>"):]
    pi_row = pi_row[:pi_row.index('                                <Grid Grid.Row="1">')]
    pi_row = (pi_row.replace('<ColumnDefinition Width="171" />', '<ColumnDefinition Width="140" />')
                    .replace('Style="{StaticResource A_Style_Control_PIDisplay}"', 'Style="{StaticResource A_Style_Control_PIDisplay_Small}"'))
    stats = block(rp, '<Grid x:Name="PerformanceBars"', "</Grid>") + block(rp, '<Grid x:Name="PerformanceStats"', "</Grid>")
    stats = once(stats, 'Margin="40,30,40,40"', 'Margin="24,16,24,16"')
    stats = once(stats, 'Margin="40,14,40,40"', 'Margin="24,10,24,16"')
    frame = FRAME.replace("{PI_ROW}\n", reindent(pi_row, 44)).replace("{STATS}\n", reindent(stats, 44))

    j = out.index("</ResourceDictionary>")
    out = out[:j] + RESOURCES + out[j:]
    a = out.index('<Border x:Name="Frame"')
    a = out.rindex("\n", 0, a) + 1
    b = out.rindex("</Border>", a, out.rindex("</Page>"))
    b = out.index("\n", b) + 1
    out = out[:a] + frame + out[b:]
    once(out, 'x:Name="List"', 'x:Name="List"')
    Path(sys.argv[2]).write_text(out, encoding="utf-8", newline="\n")
    print(f"wrote {sys.argv[2]} {len(out)} chars")
