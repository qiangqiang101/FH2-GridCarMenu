"""Builds xaml/A_LoadSave.xaml (the garage's My Designs, My Vinyl Groups and the save-design list) from the game's original.

usage: python gen_loadsave.py <original A_LoadSave.xaml> <output>

The page laid out as the designs page (gen_designs.py) and GridCarMenu's car page: the title, a 360 px info column (the
creator's gamer picture, the design's name, car, layers, date, creator and popularity), an 8 px gap and the three-row grid
of white tiles (the design's name and car over its picture). The page's visual states (Design catalog, Save design,
vinyl groups...) set the title, the list's Tag and hide LayersInfo / CentrePanel / RightPanel: those names are kept.
Only the ScenePadding Border inside LayoutRoot is replaced (LayoutRoot holds the visual states).
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gen_designs import GAMER_PIC, RESOURCES as DESIGN_RESOURCES, once  # noqa: E402

RESOURCES = DESIGN_RESOURCES.replace("the designs as the car page's grid", "the saved designs as the car page's grid")
for old, new in (("GCM_Style_DesignEmptyTile", "GCM_Style_SavedEmptyTile"),
                 ("GCM_DataTemplate_DesignTile", "GCM_DataTemplate_SavedTile"),
                 ("GCM_Style_DesignGrid", "GCM_Style_SavedGrid"),
                 ("{Binding Filename, Converter", "{Binding DisplayName, Converter"),
                 ("{Binding UserProfile.FormattedGamertag}", "{Binding CarDisplayName}")):
    assert old in RESOURCES, old
    RESOURCES = RESOURCES.replace(old, new)
# the picture: the item's Thumbnail (a saved file: no download, no spinner)
a = RESOURCES.index("                            <!-- as the game's carousel")
b = RESOURCES.index("/>", RESOURCES.index("<ProgressBar", a)) + 2
b = RESOURCES.index("\n", b) + 1
RESOURCES = RESOURCES[:a] + '''                            <local:FZMaterial Grid.Row="2" ImageSource="{Binding Thumbnail}" Stretch="Uniform" Width="256" Height="144" Margin="0,0,0,8" HorizontalAlignment="Center" VerticalAlignment="Center" />
''' + RESOURCES[b:]
assert "IsReady" not in RESOURCES and "Design" not in RESOURCES.replace("A_Style_FZMaterial", "")

FRAME = '''            <Border Style="{StaticResource A_Style_Border_ScenePadding}">
                <Grid Style="{StaticResource A_Style_FrameworkElement_ScreenTilt}">
                    <Grid Style="{StaticResource A_Style_FrameworkElement_DefaultTransition_0}">
                        <StackPanel Margin="0, 24, 0, 0">
                            <!-- (the page's visual states set the title) -->
                            <ContentControl x:Name="ContentControl_SceneTitle" Content="{local:Loc Livery.IDS_SaveDesign}"
                                            Style="{StaticResource A_Style_ContentControl_ScreenTitleBlock}" HorizontalAlignment="Left" VerticalAlignment="Top" />
                            <Grid Margin="0, 12, 0, 0" Height="720">
                                <Grid.ColumnDefinitions>
                                    <ColumnDefinition Width="360" />
                                    <ColumnDefinition Width="8" />
                                    <ColumnDefinition />
                                </Grid.ColumnDefinitions>

                                <!-- the info panel's frosted glass shows the tiles sliding under it (as the car page's) -->
                                <local:FZMaterialGlassCapture Grid.Column="0" Panel.ZIndex="5" />

                                <Grid x:Name="CentreContent" Panel.ZIndex="10" Grid.Column="0" VerticalAlignment="Top" Margin="0,12,0,0" Height="696"
                                      DataContext="{Binding SelectedItem, ElementName=ItemList}">
                                    <Grid x:Name="LeftPanel">
                                        <local:FZMaterial Style="{StaticResource A_Style_FZMaterial_GlassPanel_Background}" />
                                        <StackPanel>
                                            <!-- the creator's gamer picture (as the designs page) -->
{GAMER_PIC}                                            </Grid>
                                            <ContentControl Content="{Binding DisplayName}" Style="{StaticResource A_Style_ContentControl_Header}" />
                                            <!-- the design's car (designs of any car are listed): its maker, then its name -->
                                            <ItemsControl Style="{StaticResource A_Style_ItemsControl_DesignSelection_InfoBlock}"
                                                          Visibility="{Binding IsNewItem, Converter={StaticResource InverseBoolVisConverter}}">
                                                <local:FZTextBlock Text="{Binding CarMakeName}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                                <local:FZTextBlock Text="{Binding CarDisplayName}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoValue}" />
                                            </ItemsControl>
                                            <!-- layers and date side by side, one row (the panel's height has room for popularity then);
                                                 LayersInfo collapsed (the page's photo state) leaves the date at the left -->
                                            <ItemsControl Style="{StaticResource A_Style_ItemsControl_DesignSelection_InfoBlock}">
                                                <StackPanel Orientation="Horizontal">
                                                    <!-- a divider at its right, from the row's divider above to the one below (the block's 20 px margins) -->
                                                    <Grid x:Name="LayersInfo" Width="140">
                                                        <StackPanel>
                                                            <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelLayers}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                                            <local:FZTextBlock Text="{Binding CurrentLayerCount}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoValue}" />
                                                        </StackPanel>
                                                        <local:FZMaterial Style="{StaticResource A_Style_FZMaterial_Panel_Divider}" Width="2" HorizontalAlignment="Right"
                                                                          VerticalAlignment="Stretch" Margin="0,-20,14,-20" />
                                                    </Grid>
                                                    <StackPanel x:Name="DateInfo">
                                                        <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelDate}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                                        <local:FZTextBlock Text="{Binding DateCreated}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoValue}" />
                                                    </StackPanel>
                                                </StackPanel>
                                            </ItemsControl>
                                            <!-- the last block: no divider under it -->
                                            <StackPanel x:Name="CreatorInfo" Margin="25,20,25,0">
                                                <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelCreator}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                                <local:FZTextBlock Text="{Binding UserProfile.FormattedGamertag}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoValue}" />
                                            </StackPanel>
                                            <!-- a shared design's popularity -->
                                            <Grid Visibility="{Binding IsLocalFile, Converter={StaticResource BoolVisConverter}}">
                                                <Grid Visibility="{Binding IsPopularityReady, Converter={StaticResource BoolVisConverter}}">
                                                    <!-- a divider over it (with it: none when it isn't shown) -->
                                                    <StackPanel x:Name="PopularityInfo" Margin="0,20,0,0" Visibility="{Binding IsShared, Converter={StaticResource BoolVisConverter}}">
                                                        <local:FZMaterial Style="{StaticResource A_Style_FZMaterial_Panel_Divider}" Height="2" />
                                                        <StackPanel Margin="25,20,25,0">
                                                            <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelPopularity}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                                            <local:DeltaProgressBar Style="{StaticResource A_Style_DeltaProgressBar_Popularity}" HorizontalAlignment="Left" Margin="0,8,0,0"
                                                                                    BaseValue="{Binding Popularity}" NewValue="{Binding Popularity}" />
                                                        </StackPanel>
                                                    </StackPanel>
                                                </Grid>
                                            </Grid>
                                        </StackPanel>
                                    </Grid>
                                    <!-- the original page's other panels, kept for its visual states, not shown -->
                                    <Grid x:Name="CentrePanel" Visibility="Collapsed" />
                                    <ContentControl x:Name="RightPanel" Visibility="Collapsed" />
                                </Grid>

                                <Grid Grid.Column="2" KeyboardNavigation.DirectionalNavigation="Contained">
                                    <local:ItemsSelector x:Name="ItemList" Style="{StaticResource GCM_Style_SavedGrid}" ItemsSource="{Binding ListItemsSource}"
                                                         Tag="{StaticResource A_ControlTemplate_Control_Carousel6_UniformScaledItemContent}" />
                                </Grid>
                            </Grid>
                        </StackPanel>
                    </Grid>
                </Grid>
            </Border>
'''


if __name__ == "__main__":
    src = Path(sys.argv[1]).read_text(encoding="utf-8-sig").replace("\r\n", "\n").replace("\t", "    ")
    out = src
    j = out.index("</ResourceDictionary>")
    out = out[:j] + RESOURCES + out[j:]
    # the ScenePadding Border (after the BottomBar), up to its closing tag before </Grid>\n    </Canvas>\n</Page>
    a = out.index('<Border Style="{StaticResource A_Style_Border_ScenePadding}">')
    a = out.rindex("\n", 0, a) + 1
    b = out.rindex("</Border>", a, out.rindex("</Canvas>"))
    b = out.index("\n", b) + 1
    # (the picture block one level deeper than on the designs page: LeftPanel's StackPanel)
    pic = "".join("    " + line if line.strip() else line for line in GAMER_PIC.splitlines(keepends=True))
    out = out[:a] + FRAME.replace("{GAMER_PIC}", pic) + out[b:]
    once(out, 'x:Name="ItemList"', 'x:Name="ItemList"')
    Path(sys.argv[2]).write_text(out, encoding="utf-8", newline="\n")
    print(f"wrote {sys.argv[2]} {len(out)} chars")
