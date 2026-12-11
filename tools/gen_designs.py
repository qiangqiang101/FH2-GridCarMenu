"""Builds xaml/A_RecommendedDesigns.xaml from the game's original A_RecommendedDesigns.xaml.

usage: python gen_designs.py <original A_RecommendedDesigns.xaml> <output>

Recommended Designs (and the other design lists on that page) laid out as GridCarMenu's car page: the same frame
(title, then a 360 px info column, an 8 px gap and the grid), the same 289 x 223 white tiles (the design's name and
creator over its picture (no car name: they're all for the one car); the selected one grows with an orange border), in a
three-row grid that slides (the game's carousel panel, laid out by GridCarMenu's layout.cpp as a "plain grid": an
ItemsSelector's panel 305 x 232). The page's own Frame is replaced; the names its code may look for are kept.
"""
import sys
from pathlib import Path

RESOURCES = '''
            <!-- ==== GridCarMenu: the designs as the car page's grid ==== -->
            <Color x:Key="GCM_Color_Bar">#FF1B2A36</Color>
            <Color x:Key="GCM_Color_SubText">#FF6A747D</Color>
            <Size x:Key="GCM_Size_GamerPic">208,208</Size>
            <Style x:Key="GCM_Style_DesignEmptyTile" TargetType="{x:Type Control}">
                <Setter Property="Focusable" Value="False"/>
                <Setter Property="Panel.ZIndex" Value="-10"/>
                <Setter Property="Template">
                    <Setter.Value>
                        <ControlTemplate>
                            <local:FZMaterial Style="{StaticResource A_Style_FZMaterial_TileEmpty_Background}"
                                              Width="289" Height="223" HorizontalAlignment="Left" VerticalAlignment="Top" Margin="27,4,0,0" />
                        </ControlTemplate>
                    </Setter.Value>
                </Setter>
            </Style>
            <DataTemplate x:Key="GCM_DataTemplate_DesignTile">
                <DataTemplate.Resources>
                    <Storyboard x:Key="GCM_SelectStory">
                        <DoubleAnimationUsingKeyFrames Storyboard.TargetProperty="(UIElement.RenderTransform).(TransformGroup.Children)[0].(ScaleTransform.ScaleX)" Storyboard.TargetName="ScaledContainer"><EasingDoubleKeyFrame KeyTime="0:0:0.15" Value="1.065"/></DoubleAnimationUsingKeyFrames>
                        <DoubleAnimationUsingKeyFrames Storyboard.TargetProperty="(UIElement.RenderTransform).(TransformGroup.Children)[0].(ScaleTransform.ScaleY)" Storyboard.TargetName="ScaledContainer"><EasingDoubleKeyFrame KeyTime="0:0:0.15" Value="1.065"/></DoubleAnimationUsingKeyFrames>
                        <DoubleAnimationUsingKeyFrames Storyboard.TargetProperty="(UIElement.Opacity)" Storyboard.TargetName="FocusHighlight"><EasingDoubleKeyFrame KeyTime="0:0:0.15" Value="1"/></DoubleAnimationUsingKeyFrames>
                        <Int32AnimationUsingKeyFrames Storyboard.TargetProperty="(Panel.ZIndex)" Storyboard.Target="{Binding RelativeSource={RelativeSource AncestorType=ContentPresenter}}"><EasingInt32KeyFrame KeyTime="0:0:0.15" Value="20"/></Int32AnimationUsingKeyFrames>
                    </Storyboard>
                    <Storyboard x:Key="GCM_DeselectStory">
                        <DoubleAnimationUsingKeyFrames Storyboard.TargetProperty="(UIElement.RenderTransform).(TransformGroup.Children)[0].(ScaleTransform.ScaleX)" Storyboard.TargetName="ScaledContainer"><EasingDoubleKeyFrame KeyTime="0:0:0.15" Value="1.0"/></DoubleAnimationUsingKeyFrames>
                        <DoubleAnimationUsingKeyFrames Storyboard.TargetProperty="(UIElement.RenderTransform).(TransformGroup.Children)[0].(ScaleTransform.ScaleY)" Storyboard.TargetName="ScaledContainer"><EasingDoubleKeyFrame KeyTime="0:0:0.15" Value="1.0"/></DoubleAnimationUsingKeyFrames>
                        <DoubleAnimationUsingKeyFrames Storyboard.TargetProperty="(UIElement.Opacity)" Storyboard.TargetName="FocusHighlight"><EasingDoubleKeyFrame KeyTime="0:0:0.15" Value="0"/></DoubleAnimationUsingKeyFrames>
                        <Int32AnimationUsingKeyFrames Storyboard.TargetProperty="(Panel.ZIndex)" Storyboard.Target="{Binding RelativeSource={RelativeSource AncestorType=ContentPresenter}}"><EasingInt32KeyFrame KeyTime="0:0:0.15" Value="0"/></Int32AnimationUsingKeyFrames>
                    </Storyboard>
                </DataTemplate.Resources>
                <Canvas x:Name="OuterContainer" Width="289" Height="223" Margin="27,4,0,5" HorizontalAlignment="Left" VerticalAlignment="Top">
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
                            </Grid.RowDefinitions>
                            <local:FZTextBlock Grid.Row="0" Text="{Binding Filename, Converter={StaticResource A_StringToUpper}}"
                                               Style="{StaticResource A_Style_FZTextBlock_Heading_Small}" Color="{StaticResource A_Color_Tile_Text}"
                                               TextTrimming="CharacterEllipsis" Width="265" TextAlignment="Center" HorizontalAlignment="Center" Margin="12,4,12,0" />
                            <local:FZTextBlock Grid.Row="1" Text="{Binding UserProfile.FormattedGamertag}"
                                               Style="{StaticResource A_Style_FZTextBlock_Heading_Small}" FontSize="23" Color="{StaticResource GCM_Color_SubText}"
                                               TextTrimming="CharacterEllipsis" Width="265" TextAlignment="Center" HorizontalAlignment="Center" Margin="12,-8,12,0" />
                            <!-- as the game's carousel: the picture once the design is ready (downloaded), a spinner until then -->
                            <local:FZMaterial Grid.Row="2" ImageSource="{Binding SmallThumbnail}" Stretch="Uniform" Width="256" Height="144" Margin="0,0,0,8" HorizontalAlignment="Center" VerticalAlignment="Center"
                                              Visibility="{Binding IsReady, Converter={StaticResource A_FZBooleanToVisibilityConverter}}" />
                            <ProgressBar Grid.Row="2" IsIndeterminate="True" Style="{StaticResource A_Style_ProgressBar_WaitSpinnerDark}" HorizontalAlignment="Center" VerticalAlignment="Center"
                                         Visibility="{Binding IsReady, Converter={StaticResource A_FZBooleanToVisibilityConverter_Inverse}}" />
                        </Grid>
                        <Border x:Name="FocusHighlight" Opacity="0" BorderThickness="5" IsHitTestVisible="False">
                            <Border.BorderBrush><SolidColorBrush Color="{StaticResource A_Color_TileSelected_Background}" /></Border.BorderBrush>
                        </Border>
                    </Grid>
                </Canvas>
                <DataTemplate.Triggers>
                    <DataTrigger Binding="{Binding (Selector.IsSelected), RelativeSource={RelativeSource Self}}" Value="True">
                        <DataTrigger.ExitActions><BeginStoryboard HandoffBehavior="SnapshotAndReplace" Storyboard="{StaticResource GCM_DeselectStory}"/></DataTrigger.ExitActions>
                        <DataTrigger.EnterActions><BeginStoryboard HandoffBehavior="SnapshotAndReplace" Storyboard="{StaticResource GCM_SelectStory}"/></DataTrigger.EnterActions>
                    </DataTrigger>
                </DataTemplate.Triggers>
            </DataTemplate>
            <Style x:Key="GCM_Style_DesignGrid" TargetType="{x:Type local:ItemsSelector}" BasedOn="{StaticResource A_Style_Carousel6ItemList}">
                <Setter Property="ClipToBounds" Value="False" />
                <Setter Property="Margin" Value="0" />
                <Setter Property="Width" Value="1396" />
                <Setter Property="Height" Value="720" />
                <Setter Property="VerticalAlignment" Value="Top" />
                <Setter Property="HorizontalAlignment" Value="Left" />
                <Setter Property="ItemTemplate" Value="{StaticResource GCM_DataTemplate_DesignTile}" />
                <Setter Property="Template">
                    <Setter.Value>
                        <ControlTemplate>
                            <local:VirtualizingScrollPanel x:Name="GCM_ScrollPanel" FocusItemIndex="1" ItemWidth="298" ItemHeight="232" IsItemsHost="True"
                                Padding="298,0,0,0" Margin="0,12,0,0" SlideDuration="0:0:0.267"
                                EmptyItemStyle="{StaticResource GCM_Style_DesignEmptyTile}"
                                KeyboardNavigation.DirectionalNavigation="Contained" />
                            <ControlTemplate.Triggers>
                                <!-- the "Scroll animation" setting off (GridCarMenu's page text "0"): no slide -->
                                <DataTrigger Binding="{Binding FH2Mod_Text_GridCarMenu_Slide}" Value="0">
                                    <Setter TargetName="GCM_ScrollPanel" Property="SlideDuration" Value="0:0:0.001" />
                                </DataTrigger>
                            </ControlTemplate.Triggers>
                        </ControlTemplate>
                    </Setter.Value>
                </Setter>
            </Style>
'''

GAMER_PIC = '''                                        <Grid Height="200">
                                            <!-- asked for as the page opens, the converter gives a picture not loaded yet (white until another one
                                                 is selected): the game's fallback picture first, the creator's from a moment later (GCM_PicTimer) -->
                                            <Border x:Name="GCM_PicTimer" Width="1" Height="1" HorizontalAlignment="Left" VerticalAlignment="Top" Tag="0">
                                                <Border.Style>
                                                    <Style TargetType="Border">
                                                        <Style.Triggers>
                                                            <EventTrigger RoutedEvent="FrameworkElement.Loaded">
                                                                <BeginStoryboard>
                                                                    <Storyboard>
                                                                        <ObjectAnimationUsingKeyFrames Storyboard.TargetProperty="(FrameworkElement.Tag)" BeginTime="0:0:1.5">
                                                                            <DiscreteObjectKeyFrame KeyTime="0" Value="1"/>
                                                                        </ObjectAnimationUsingKeyFrames>
                                                                    </Storyboard>
                                                                </BeginStoryboard>
                                                            </EventTrigger>
                                                        </Style.Triggers>
                                                    </Style>
                                                </Border.Style>
                                            </Border>
                                            <local:FZMaterial Width="168" Height="168" Stretch="Uniform" HorizontalAlignment="Center" VerticalAlignment="Center">
                                                <local:FZMaterial.Style>
                                                    <Style TargetType="local:FZMaterial">
                                                        <Setter Property="ImageSource" Value="{StaticResource A_BitmapImage_GamerPicFallback}" />
                                                        <Style.Triggers>
                                                            <DataTrigger Binding="{Binding Tag, ElementName=GCM_PicTimer}" Value="1">
                                                                <Setter Property="ImageSource" Value="{Binding UserProfile, Converter={StaticResource A_GamerPicConverter}, ConverterParameter={StaticResource GCM_Size_GamerPic}}" />
                                                            </DataTrigger>
                                                        </Style.Triggers>
                                                    </Style>
                                                </local:FZMaterial.Style>
                                            </local:FZMaterial>
                                            <local:FZMaterial VerticalAlignment="Bottom" Style="{StaticResource A_Style_FZMaterial_Panel_Divider}" Height="2" />
'''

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

                            <Grid x:Name="CentreContent" Panel.ZIndex="10" Grid.Column="0" VerticalAlignment="Top" Margin="0,12,0,0" Height="696"
                                  DataContext="{Binding SelectedItem, ElementName=DesignList}">
                                <Grid x:Name="LeftPanel">
                                    <local:FZMaterial Style="{StaticResource A_Style_FZMaterial_GlassPanel_Background}" />
                                    <StackPanel Visibility="{Binding HasItems, ElementName=DesignList, Converter={StaticResource A_FZBooleanToVisibilityConverter}}">
                                        <!-- the creator's gamer picture (where the car page has the maker's logo; FH4 on have it there) -->
{GAMER_PIC}                                        </Grid>
                                        <ContentControl Content="{Binding Filename}" Style="{StaticResource A_Style_ContentControl_Header}" />
                                        <ItemsControl Style="{StaticResource A_Style_ItemsControl_DesignSelection_InfoBlock}">
                                            <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelCreator}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                            <local:FZTextBlock Text="{Binding UserProfile.FormattedGamertag}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoValue}" />
                                        </ItemsControl>
                                        <ItemsControl Style="{StaticResource A_Style_ItemsControl_DesignSelection_InfoBlock}">
                                            <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelCreatorFollowed}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                            <Grid Visibility="{Binding IsReady, Converter={StaticResource A_FZBooleanToVisibilityConverter}}">
                                                <local:FZTextBlock Text="{local:Loc Storefront.IDS_CreatorFollowed}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoValue}"
                                                                   Visibility="{Binding IsCreatorFollowed, Converter={StaticResource A_FZBooleanToVisibilityConverter}}" />
                                                <local:FZTextBlock Text="{local:Loc Storefront.IDS_CreatorNotFollowed}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoValue}"
                                                                   Visibility="{Binding IsCreatorFollowed, Converter={StaticResource A_FZBooleanToVisibilityConverter_Inverse}}" />
                                            </Grid>
                                        </ItemsControl>
                                        <ItemsControl Style="{StaticResource A_Style_ItemsControl_DesignSelection_InfoBlock}">
                                            <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelRecommendation}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                            <local:FZTextBlock Text="{Binding ReasonCurated}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoValue}" />
                                        </ItemsControl>
                                        <!-- the last block: no divider under it (it hung below the panel) -->
                                        <StackPanel Margin="25,20,25,0">
                                            <local:FZTextBlock Text="{local:Loc Storefront.IDS_LabelPopularity}" Style="{StaticResource A_Style_FZTextBlock_DesignSelection_InfoLabel}" />
                                            <local:DeltaProgressBar Style="{StaticResource A_Style_DeltaProgressBar_Popularity}" HorizontalAlignment="Left" Margin="0,8,0,0"
                                                                    BaseValue="{Binding Popularity}" NewValue="{Binding Popularity}" />
                                        </StackPanel>
                                    </StackPanel>
                                    <!-- no designs: the page's own message -->
                                    <local:FZTextBlock Text="{Binding NoUserContentAvailableDescription, RelativeSource={RelativeSource FindAncestor, AncestorType=Page}}"
                                                       Style="{StaticResource A_Style_FZTextBlock_BodyActive}" FontSize="24" TextWrapping="Wrap" Margin="30"
                                                       VerticalAlignment="Center" TextAlignment="Center"
                                                       Visibility="{Binding HasItems, ElementName=DesignList, Converter={StaticResource A_FZBooleanToVisibilityConverter_Inverse}}" />
                                    <ProgressBar IsIndeterminate="True" Style="{StaticResource A_Style_ProgressBar_WaitSpinner}" Height="56" VerticalAlignment="Center" HorizontalAlignment="Center"
                                                 Visibility="{Binding IsDownloading, RelativeSource={RelativeSource FindAncestor, AncestorType=Page}, Converter={StaticResource A_FZBooleanToVisibilityConverter}}" />
                                </Grid>
                                <!-- the original page's other panels, kept for its code, not shown -->
                                <Grid x:Name="CentrePanel" Visibility="Collapsed" />
                                <ContentControl x:Name="RightPanel" Visibility="Collapsed" />
                            </Grid>

                            <Grid Grid.Column="2" KeyboardNavigation.DirectionalNavigation="Contained">
                                <local:ItemsSelector x:Name="DesignList" Style="{StaticResource GCM_Style_DesignGrid}"
                                                     ItemsSource="{Binding UserContentDataSource}" />
                            </Grid>
                        </Grid>
                    </StackPanel>
                </Grid>
            </Grid>
        </Border>
'''


def once(text, old, new):
    assert text.count(old) == 1, f"not found once: {old[:70]}"
    return text.replace(old, new, 1)


if __name__ == "__main__":
    src = Path(sys.argv[1]).read_text(encoding="utf-8-sig").replace("\r\n", "\n").replace("\t", "    ")
    out = src
    j = out.index("</ResourceDictionary>")
    out = out[:j] + RESOURCES + out[j:]
    a = out.index('<Border x:Name="Frame"')
    a = out.rindex("\n", 0, a) + 1
    b = out.index("</Border>", a)
    # the Frame's own closing tag: the last </Border> before </Grid>\n</Page>
    b = out.rindex("</Border>", a, out.rindex("</Page>"))
    b = out.index("\n", b) + 1
    out = out[:a] + FRAME.replace("{GAMER_PIC}", GAMER_PIC) + out[b:]
    Path(sys.argv[2]).write_text(out, encoding="utf-8", newline="\n")
    print(f"wrote {sys.argv[2]} {len(out)} chars")
