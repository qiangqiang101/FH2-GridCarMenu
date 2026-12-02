"""Builds xaml/A_MessageBox.xaml from the game's original A_MessageBox.xaml.

usage: python gen_messagebox.py <original A_MessageBox.xaml> <output>

The original is UI\\Scenes\\Anthem\\A_MessageBox.xaml in the game's media\\UI.zip: the game's pop-up menus (the
car pages' Sort and Filter, "Select an Action"...). GridCarMenu's Jump to manufacturer opens one of them with the
car page's groups. While the page text FH2Mod_Text_GridCarMenu_Picker is "1" (only for that pop-up), its list is a
four-column grid of name tiles, as Extra Options' Jump to manufacturer has it in Forza Horizon 3. Extra Options'
own pickers (its rim picker in Rim Style) get its grid of logo tiles while its EOMakeGrid is True: Extra Options
would add those styles to this page itself, but leaves a page that has "EO_MakeMenu" in it alone, so they're here.
Every other pop-up keeps the game's look.
"""
import sys
from pathlib import Path

PICKER = '{Binding FH2Mod_Text_GridCarMenu_Picker}'

styles = f'''
            <!-- GridCarMenu's Jump to manufacturer (EO_MakeMenu: Extra Options leaves a page with that name alone) -->
            <!-- The game's menu item (A_Style_ListBoxItem_TextMenu_Default: the Filter list's, with its pop-out and colour
                 on focus), as a tile; its name centred -->
            <DataTemplate x:Key="GCM_MakeName">
                <local:FZTextBlock Text="{{Binding Text, Converter={{StaticResource A_StringToUpper}}}}"
                                   Style="{{StaticResource A_Style_FZTextBlock_OptionText}}" HorizontalAlignment="Center" />
            </DataTemplate>
            <Style x:Key="GCM_MakeTile" TargetType="{{x:Type ListBoxItem}}" BasedOn="{{StaticResource A_Style_ListBoxItem_TextMenu_Default}}">
                <Setter Property="Width" Value="348" />
                <Setter Property="Height" Value="50" />
                <Setter Property="Margin" Value="2" />
                <Setter Property="HorizontalContentAlignment" Value="Stretch" />
            </Style>

            <!-- Extra Options' Jump to manufacturer (its rim picker in Rim Style: Y), as its fh2/manufacturer_jump_xaml.h adds it to
                 this page: on while its EOMakeGrid is True. Extra Options leaves this page alone (EO_MakeMenu is in it), so it's here. -->
            <Style x:Key="EO_MakeThumb" TargetType="Thumb"><Setter Property="Focusable" Value="False"/><Setter Property="Template"><Setter.Value><ControlTemplate TargetType="Thumb"><Border CornerRadius="3" Background="#FFCDCDCD"/></ControlTemplate></Setter.Value></Setter></Style>
            <Style x:Key="EO_MakeScrollBar" TargetType="ScrollBar"><Setter Property="Focusable" Value="False"/><Setter Property="Template"><Setter.Value><ControlTemplate TargetType="ScrollBar"><Grid Width="1416" Height="8" SnapsToDevicePixels="True"><Border CornerRadius="3" Background="#665A646A"/><Track x:Name="PART_Track" Orientation="Horizontal" IsDirectionReversed="False" Minimum="{{TemplateBinding Minimum}}" Maximum="{{TemplateBinding Maximum}}" Value="{{TemplateBinding Value}}" ViewportSize="{{TemplateBinding ViewportSize}}" SnapsToDevicePixels="True"><Track.Thumb><Thumb MinWidth="36" Height="8" Style="{{StaticResource EO_MakeThumb}}"/></Track.Thumb></Track></Grid></ControlTemplate></Setter.Value></Setter></Style>
            <Style x:Key="EO_MakeScrollViewer" TargetType="ScrollViewer"><Setter Property="Template"><Setter.Value><ControlTemplate TargetType="ScrollViewer"><Grid Width="1440" Height="720" UseLayoutRounding="True" SnapsToDevicePixels="True"><Grid.RowDefinitions><RowDefinition Height="688"/><RowDefinition Height="32"/></Grid.RowDefinitions><ScrollContentPresenter x:Name="PART_ScrollContentPresenter" Content="{{TemplateBinding Content}}" CanContentScroll="{{TemplateBinding CanContentScroll}}" ClipToBounds="True"/><ScrollBar x:Name="PART_HorizontalScrollBar" Grid.Row="1" Width="1416" Height="8" Margin="12,16,12,8" Orientation="Horizontal" Minimum="0" Maximum="{{TemplateBinding ScrollableWidth}}" Value="{{TemplateBinding HorizontalOffset}}" ViewportSize="{{TemplateBinding ViewportWidth}}" Visibility="{{TemplateBinding ComputedHorizontalScrollBarVisibility}}" Style="{{StaticResource EO_MakeScrollBar}}"/></Grid></ControlTemplate></Setter.Value></Setter></Style>
            <Style x:Key="EO_MakeItem" TargetType="ListBoxItem"><Setter Property="Width" Value="238"/><Setter Property="Height" Value="170"/><Setter Property="Margin" Value="0,0,2,2"/><Setter Property="FocusVisualStyle" Value="{{x:Null}}"/><Setter Property="Template"><Setter.Value><ControlTemplate TargetType="ListBoxItem"><Border x:Name="Tile" Background="#FF252E34" BorderThickness="0,0,0,6" BorderBrush="Transparent"><Grid><Grid.RowDefinitions><RowDefinition Height="128"/><RowDefinition/></Grid.RowDefinitions><local:FZMaterial x:Name="CarLogo" ImageSource="{{Binding EOMakeCar.ManufacturerIcon}}" Stretch="Uniform" Margin="20,12,20,6"/><local:FZMaterial x:Name="RimLogo" Visibility="Collapsed" ImageSource="{{Binding EOMakeLogo}}" Stretch="Uniform" Margin="20,12,20,6"/><local:FZTextBlock x:Name="MakerName" Grid.Row="1" Text="{{Binding EOMakeLabel}}" Style="{{StaticResource A_Style_FZTextBlock_Body_Tight}}" Color="#FFF5F5F5" HorizontalAlignment="Center" VerticalAlignment="Center" Margin="6,0"/></Grid></Border><ControlTemplate.Triggers><DataTrigger Binding="{{Binding EOMakeRim}}" Value="True"><Setter TargetName="CarLogo" Property="Visibility" Value="Collapsed"/><Setter TargetName="RimLogo" Property="Visibility" Value="Visible"/></DataTrigger><Trigger Property="IsSelected" Value="True"><Setter TargetName="Tile" Property="BorderBrush" Value="#FFFF4C14"/><Setter TargetName="Tile" Property="Background" Value="#FF414E57"/></Trigger><DataTrigger Binding="{{Binding EOMakeAftermarket}}" Value="True"><Setter TargetName="Tile" Property="Background" Value="#FFFFFFFF"/><Setter TargetName="MakerName" Property="Color" Value="#FF252E34"/></DataTrigger></ControlTemplate.Triggers></ControlTemplate></Setter.Value></Setter></Style>
            <Style x:Key="GCM_MakeFrame" TargetType="ContentControl" BasedOn="{{StaticResource A_Style_ContentControl_ScreenTilt}}"><Style.Triggers><DataTrigger Binding="{{Binding EOMakeGrid}}" Value="True"><Setter Property="Template"><Setter.Value><ControlTemplate TargetType="ContentControl"><ContentPresenter Content="{{TemplateBinding Content}}" ContentTemplate="{{TemplateBinding ContentTemplate}}"/></ControlTemplate></Setter.Value></Setter></DataTrigger></Style.Triggers></Style>
            <Style x:Key="GCM_MakeMenu" TargetType="{{x:Type local:CommonListBox}}" BasedOn="{{StaticResource A_Style_ListBox_TextMenu_Default}}">
                <Style.Triggers>
                    <DataTrigger Binding="{PICKER}" Value="1">
                        <Setter Property="Width" Value="1440" />
                        <Setter Property="MaxHeight" Value="648" />
                        <Setter Property="ItemContainerStyle" Value="{{StaticResource GCM_MakeTile}}" />
                        <Setter Property="ItemTemplate" Value="{{StaticResource GCM_MakeName}}" />
                        <Setter Property="Template">
                            <Setter.Value>
                                <ControlTemplate TargetType="{{x:Type local:CommonListBox}}">
                                    <!-- The game's menu scroll bar (the Filter list's), beside the grid when it doesn't fit -->
                                    <ScrollViewer Style="{{StaticResource A_Style_ScrollViewer_TextMenu}}" MaxHeight="648" Focusable="False"
                                                  CanContentScroll="False" HorizontalScrollBarVisibility="Disabled" VerticalScrollBarVisibility="Auto">
                                        <WrapPanel Orientation="Horizontal" Width="1408" Margin="50,0,50,0" HorizontalAlignment="Center"
                                                   IsItemsHost="True" Focusable="False" />
                                    </ScrollViewer>
                                </ControlTemplate>
                            </Setter.Value>
                        </Setter>
                    </DataTrigger>
                    <DataTrigger Binding="{{Binding EOMakeGrid}}" Value="True"><Setter Property="Width" Value="1440"/><Setter Property="MaxWidth" Value="1440"/><Setter Property="Height" Value="720"/><Setter Property="ScrollViewer.CanContentScroll" Value="False"/><Setter Property="ItemContainerStyle" Value="{{StaticResource EO_MakeItem}}"/><Setter Property="Template"><Setter.Value><ControlTemplate TargetType="{{x:Type local:CommonListBox}}"><ScrollViewer Width="1440" Height="720" Focusable="False" UseLayoutRounding="True" SnapsToDevicePixels="True" HorizontalScrollBarVisibility="Auto" VerticalScrollBarVisibility="Disabled" CanContentScroll="False" Style="{{StaticResource EO_MakeScrollViewer}}"><WrapPanel Height="688" Orientation="Vertical" ItemWidth="240" ItemHeight="172" IsItemsHost="True"/></ScrollViewer></ControlTemplate></Setter.Value></Setter></DataTrigger>
                </Style.Triggers>
            </Style>
            <Style x:Key="GCM_MakeDialog" TargetType="StackPanel" BasedOn="{{StaticResource A_Style_FrameworkElement_DefaultTransition_0}}">
                <Setter Property="Width" Value="550" />
                <Style.Triggers>
                    <DataTrigger Binding="{PICKER}" Value="1">
                        <Setter Property="Width" Value="1440" />
                    </DataTrigger>
                    <DataTrigger Binding="{{Binding EOMakeGrid}}" Value="True"><Setter Property="Width" Value="1440"/></DataTrigger>
                </Style.Triggers>
            </Style>
'''


def replace_once(text, old, new):
    assert text.count(old) == 1, f"not found once: {old[:60]}"
    return text.replace(old, new, 1)


src = Path(sys.argv[1]).read_text(encoding="utf-8-sig").replace("\r\n", "\n").replace("\t", "    ")
out = replace_once(src, "        </ResourceDictionary>\n    </Page.Resources>",
                   styles + "        </ResourceDictionary>\n    </Page.Resources>")
out = replace_once(out, '''                        Width="550"
                        Style="{StaticResource A_Style_FrameworkElement_DefaultTransition_0}" >''',
                   '''                        Style="{StaticResource GCM_MakeDialog}" >''')
out = replace_once(out, 'Style="{StaticResource A_Style_ListBox_TextMenu_Default}"', 'Style="{StaticResource GCM_MakeMenu}"')
out = replace_once(out, '<ContentControl Style="{StaticResource A_Style_ContentControl_ScreenTilt}" Focusable="False">',
                   '<ContentControl Style="{StaticResource GCM_MakeFrame}" Focusable="False">')
Path(sys.argv[2]).write_text(out, encoding="utf-8", newline="\n")
print(f"wrote {sys.argv[2]} {len(out)} chars")
