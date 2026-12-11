"""Builds xaml/A_PhotoCuration.xaml (the Photo Gallery) from the game's original A_PhotoCuration.xaml.

usage: python gen_photos.py <original A_PhotoCuration.xaml> <output>

The Photo Gallery laid out as the designs page (gen_designs.py) and GridCarMenu's car page: the title with the gallery's
tabs beside it, a 360 px info column (the creator's gamer picture, the photo's name, date, creator and popularity), an
8 px gap and a two-row grid of larger white tiles (name and creator over the photo, its date under it). The tiles and grid style are the
designs page's, renamed. The page's LayoutRoot is replaced; the names its code may look for are kept.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gen_designs import GAMER_PIC, RESOURCES as DESIGN_RESOURCES, once  # noqa: E402

RESOURCES = DESIGN_RESOURCES.replace("the designs as the car page's grid", "the photos as the car page's grid")
for old, new in (("GCM_Style_DesignEmptyTile", "GCM_Style_PhotoEmptyTile"),
                 ("GCM_DataTemplate_DesignTile", "GCM_DataTemplate_PhotoTile"),
                 ("GCM_Style_DesignGrid", "GCM_Style_PhotoGrid"),
                 ("{Binding Filename, Converter", "{Binding DisplayName, Converter")):
    RESOURCES = RESOURCES.replace(old, new)
# the picture: a photo's Thumbnail (a local file: no download, no spinner)
a = RESOURCES.index("                            <!-- as the game's carousel")
b = RESOURCES.index("/>", RESOURCES.index("<ProgressBar", a)) + 2
b = RESOURCES.index("\n", b) + 1
RESOURCES = RESOURCES[:a] + '''                            <local:FZMaterial Grid.Row="2" ImageSource="{Binding Thumbnail}" Stretch="Uniform" Width="400" Height="225" HorizontalAlignment="Center" VerticalAlignment="Center" />
                            <!-- the date the photo was taken, under it (as FH6's) -->
                            <local:FZTextBlock Grid.Row="3" Text="{Binding DateCreated}"
                                               Style="{StaticResource A_Style_FZTextBlock_Heading_Small}" FontSize="21" Color="{StaticResource GCM_Color_SubText}"
                                               TextTrimming="CharacterEllipsis" Width="265" TextAlignment="Center" HorizontalAlignment="Center" Margin="12,-2,12,4" />
''' + RESOURCES[b:]
# a fourth row for the date
RESOURCES = once(RESOURCES, '''                                <RowDefinition Height="*" />
''', '''                                <RowDefinition Height="*" />
                                <RowDefinition Height="Auto" />
''')
# two rows of larger tiles (440 x 339, 9 px apart: the panel's 449 x 348; layout.cpp takes that row height as two rows)
for old, new in (('Width="289" Height="223"', 'Width="440" Height="339"'),
                 ('Width="265"', 'Width="416"'),
                 ('ItemWidth="298" ItemHeight="232"', 'ItemWidth="449" ItemHeight="348"'),
                 ('Padding="298,0,0,0"', 'Padding="449,0,0,0"')):
    assert old in RESOURCES, old
    RESOURCES = RESOURCES.replace(old, new)
assert "IsReady" not in RESOURCES and "Design" not in RESOURCES.replace("A_Style_FZMaterial", "")

LAYOUT = '''        <Grid x:Name="LayoutRoot">
            <Border Style="{StaticResource A_Style_Border_ScenePadding}">
                <Grid Style="{StaticResource A_Style_FrameworkElement_ScreenTilt}">
                    <Grid Style="{StaticResource A_Style_FrameworkElement_DefaultTransition_0}">
                        <StackPanel Margin="0, 24, 0, 0">
                            <!-- the title, then the gallery's tabs from the grid's left edge (as the car page's group tabs) -->
                            <Grid Width="1764" HorizontalAlignment="Left">
                                <Grid.ColumnDefinitions>
                                    <ColumnDefinition Width="Auto" MinWidth="368" />
                                    <ColumnDefinition Width="*" />
                                </Grid.ColumnDefinitions>
                                <ContentControl x:Name="ContentControl_SceneTitle" Content="{local:Loc ScreenTitles.IDS_PhotoGallery}"
                                                Style="{StaticResource A_Style_ContentControl_ScreenTitleBlock}" HorizontalAlignment="Left" VerticalAlignment="Top" />
                                <local:ItemsSelector x:Name="GalleryCategoryList" Grid.Column="1" ItemsSource="{Binding Categories}"
                                                     Style="{StaticResource A_Style_ItemsSelector_TabTitle}" VerticalAlignment="Bottom" HorizontalAlignment="Left" />
                            </Grid>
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
                                    <local:FZMaterial Style="{StaticResource A_Style_FZMaterial_GlassPanel_Background}" />
                                    <StackPanel x:Name="DescriptionBlock" Visibility="{Binding HasItems, ElementName=ItemList, Converter={StaticResource A_FZBooleanToVisibilityConverter}}">
                                        <!-- the creator's gamer picture (as the designs page) -->
{GAMER_PIC}                                        </Grid>
                                        <ContentControl Content="{Binding DisplayName}" Style="{StaticResource A_Style_ContentControl_Header}" />
                                        <ItemsControl x:Name="DateInfo_Panel" Style="{StaticResource A_Style_ItemsControl_DesignSelection_InfoBlock}">
                                            <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelDate}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                            <local:FZTextBlock Text="{Binding DateCreated}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoValue}" />
                                        </ItemsControl>
                                        <ItemsControl x:Name="CreatorInfo_Panel" Style="{StaticResource A_Style_ItemsControl_DesignSelection_InfoBlock}">
                                            <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelCreator}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                            <local:FZTextBlock Text="{Binding UserProfile.FormattedGamertag}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoValue}" />
                                        </ItemsControl>
                                        <!-- the last block: no divider under it -->
                                        <StackPanel x:Name="PopularityInfo_Panel" Margin="25,20,25,0">
                                            <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelPopularity}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                            <local:DeltaProgressBar Style="{StaticResource A_Style_DeltaProgressBar_Popularity}" HorizontalAlignment="Left" Margin="0,8,0,0"
                                                                    BaseValue="{Binding Popularity}" NewValue="{Binding Popularity}" />
                                        </StackPanel>
                                    </StackPanel>
                                    <!-- no photos: the page's own message -->
                                    <local:FZTextBlock Text="{local:Loc Storefront.IDS_NoFiles}" Style="{StaticResource A_Style_FZTextBlock_BodyActive}" FontSize="24"
                                                       TextWrapping="Wrap" Margin="30" VerticalAlignment="Center" TextAlignment="Center"
                                                       Visibility="{Binding HasItems, ElementName=ItemList, Converter={StaticResource A_FZBooleanToVisibilityConverter_Inverse}}" />
                                </Grid>

                                <Grid Grid.Column="2" KeyboardNavigation.DirectionalNavigation="Contained">
                                    <local:ItemsSelector x:Name="ItemList" Style="{StaticResource GCM_Style_PhotoGrid}" ItemsSource="{Binding ListItemsSource}" />
                                </Grid>
                            </Grid>
                        </StackPanel>
                    </Grid>
                </Grid>
            </Border>
        </Grid>
'''


if __name__ == "__main__":
    src = Path(sys.argv[1]).read_text(encoding="utf-8-sig").replace("\r\n", "\n").replace("\t", "    ")
    out = src
    j = out.index("</ResourceDictionary>")
    out = out[:j] + RESOURCES + out[j:]
    a = out.index('<Canvas x:Name="LayoutRoot">')
    a = out.rindex("\n", 0, a) + 1
    b = out.rindex("</Canvas>", a, out.rindex("</Page>"))
    b = out.index("\n", b) + 1
    out = out[:a] + LAYOUT.replace("{GAMER_PIC}", GAMER_PIC) + out[b:]
    once(out, 'x:Name="ItemList"', 'x:Name="ItemList"')
    Path(sys.argv[2]).write_text(out, encoding="utf-8", newline="\n")
    print(f"wrote {sys.argv[2]} {len(out)} chars")
