%populate {
    object 'DHCPv6Server' {
        object 'Pool' {
{% let i=1 %}
{% for (let Bridge in BD.Bridges) : %}
{% i++ %}
            instance add('{{lc(Bridge)}}') {
                parameter 'Enable' = true {
                    userflags %usersetting;
                }
                parameter 'Interface' = "Device.Logical.Interface.{{i}}.";
                parameter 'IANAEnable' = true;
            }
{% endfor; %}
        }
    }
}
